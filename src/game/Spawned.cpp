// Copyright (c) 2026 Skitzelles - part of COOP Fallout, a fork of F4Multiplayer (github.com/Jolley71717/F4Multiplayer).
// GPL-3.0-or-later with the Modding and Linking exceptions; see LICENSE and EXCEPTIONS.

#include "game/Spawned.h"

#include "game/NpcSync.h"
#include "game/Puppets.h"
#include "game/Story.h"

namespace Spawned
{
	namespace
	{
		using Clock = std::chrono::steady_clock;

		constexpr std::size_t MAX_ANNOUNCED = 48;  // of ours at a time
		constexpr auto        UPKEEP_INTERVAL = 250ms;
		// One of ours that has been unloaded this long (and that nobody else runs) is withdrawn.
		constexpr auto        MISSING_FOR = 5s;
		// Copies are made within the loaded area around the player and dropped well outside it.
		constexpr float       CREATE_WITHIN = 8000.0f;
		constexpr float       DROP_BEYOND = 12000.0f;
		// After a save or load starts, copies stay away this long (the save must not contain them).
		constexpr auto        HOLD_AFTER_SAVE = 3s;

		struct Mine
		{
			std::uint32_t                    formId = 0;
			std::optional<Clock::time_point> missingSince;
		};

		struct Theirs
		{
			Protocol::ActorSpawn spawn;       // position kept up to date from its states
			std::uint32_t        formId = 0;  // our copy, 0 if there is none right now
			bool                 unusable = false;  // its base isn't an NPC in our game
			bool                 finished = false;  // its copy died and was left as an ordinary corpse
			RE::ObjectRefHandle  handle;            // our copy
			Clock::time_point    outfitAt{};
			bool                 outfitted = true;  // false: the copy still wears what the game gave it
		};

		std::mutex                                       lock;  // the two ID maps (read from event sinks)
		std::unordered_map<std::uint32_t, std::uint32_t> netByForm;
		std::unordered_map<std::uint32_t, std::uint32_t> formByNet;

		std::uint32_t                             localId = 0;
		std::uint32_t                             counter = 0;  // never reset: IDs aren't reused in a session
		std::unordered_map<std::uint32_t, Mine>   mine;
		std::unordered_map<std::uint32_t, Theirs> theirs;
		std::vector<std::vector<std::uint8_t>>    outgoing;
		Clock::time_point                         nextUpkeep{};
		Clock::time_point                         holdUntil{};
		std::uint32_t                             announced = 0;
		std::uint32_t                             withdrawn = 0;
		std::uint32_t                             copiesMade = 0;
		std::uint32_t                             copiesDropped = 0;

		// Copies we deleted since the last load, by form ID. The handle tells the very same actor from a new one the game gave that form ID to.
		std::unordered_map<std::uint32_t, RE::ObjectRefHandle> dropped;
		constexpr std::uint32_t    COPIES_RECORD = 'COPY';
		std::vector<std::uint32_t> inSave;    // live copies when the save now being written started
		std::vector<std::uint32_t> fromSave;  // copies the loaded save contains
		Clock::time_point          removeFromSaveAt{};
		std::uint32_t              removedFromSave = 0;

		// The save we loaded was made while copies of other players' actors stood in the world.
		void RemoveCopiesFromSave(Clock::time_point a_now)
		{
			if (fromSave.empty() || a_now < removeFromSaveAt) {
				return;
			}
			for (const auto id : fromSave) {
				const auto actor = RE::TESForm::GetFormByID<RE::Actor>(id);
				if (actor && !actor->IsDeleted() && !actor->IsPlayerRef() && ToNet(id) == id) {
					actor->Disable();
					actor->SetDelete(true);
					++removedFromSave;
					REX::INFO("Spawned: removed {:08X}, a copy that was in the loaded save", id);
				}
			}
			fromSave.clear();
		}

		void Map(std::uint32_t a_netId, std::uint32_t a_formId)
		{
			std::scoped_lock l{ lock };
			netByForm[a_formId] = a_netId;
			formByNet[a_netId] = a_formId;
		}

		void Unmap(std::uint32_t a_netId)
		{
			std::scoped_lock l{ lock };
			if (const auto it = formByNet.find(a_netId); it != formByNet.end()) {
				netByForm.erase(it->second);
				formByNet.erase(it);
			}
		}

		// The NPC from a plugin file that a runtime actor was made from (leveled actors get a
		// runtime base of their own that points back at it).
		std::uint32_t ShareableBase(RE::Actor* a_actor)
		{
			const auto base = a_actor->GetObjectReference();
			auto       npc = base ? base->As<RE::TESNPC>() : nullptr;
			for (int depth = 0; npc && depth < 8; ++depth) {
				if ((npc->GetFormID() >> 24) != 0xFF) {
					return npc->GetFormID();
				}
				npc = npc->faceNPC;
			}
			return 0;
		}

		// What the actor carries (things from plugin files only), equipped things first.
		std::vector<Protocol::SpawnItem> Carried(RE::Actor* a_actor)
		{
			std::vector<Protocol::SpawnItem> items;
			const auto                       list = a_actor->inventoryList;
			if (!list) {
				return items;
			}
			RE::BSAutoReadLock l{ list->rwLock };
			for (auto& entry : list->data) {
				const auto object = entry.object;
				if (!object || (object->GetFormID() >> 24) == 0xFF) {
					continue;
				}
				std::uint32_t count = 0;
				bool          equipped = false;
				for (auto stack = entry.stackData.get(); stack; stack = stack->nextStack.get()) {
					count += stack->GetCount();
					equipped = equipped || stack->IsEquipped();
				}
				if (count > 0) {
					items.push_back({ object->GetFormID(), static_cast<std::uint16_t>((std::min)(count, 0xFFFFu)), equipped });
				}
			}
			std::ranges::stable_sort(items, [](const Protocol::SpawnItem& a, const Protocol::SpawnItem& b) { return a.equipped && !b.equipped; });
			if (items.size() > Protocol::MAX_SPAWN_ITEMS) {
				items.resize(Protocol::MAX_SPAWN_ITEMS);
			}
			return items;
		}

		// Gives a copy exactly what the original carried (its own random gear and loot go).
		void Outfit(RE::Actor* a_copy, const std::vector<Protocol::SpawnItem>& a_items)
		{
			const auto id = a_copy->GetFormID();
			RE::Console::ExecuteCommand(std::format("{:08X}.removeallitems", id).c_str());
			for (const auto& item : a_items) {
				if (!RE::TESForm::GetFormByID<RE::TESBoundObject>(item.item)) {
					continue;
				}
				RE::Console::ExecuteCommand(std::format("{:08X}.additem {:08X} {}", id, item.item, item.count).c_str());
				if (item.equipped) {
					RE::Console::ExecuteCommand(std::format("{:08X}.equipitem {:08X}", id, item.item).c_str());
				}
			}
		}

		std::pair<std::uint32_t, std::uint32_t> SpaceOf(const RE::TESObjectREFR* a_ref)
		{
			const auto cell = a_ref->GetParentCell();
			if (!cell) {
				return { 0, 0 };
			}
			if (cell->IsInterior()) {
				return { cell->GetFormID(), 0 };
			}
			return { 0, cell->worldSpace ? cell->worldSpace->GetFormID() : 0 };
		}

		RE::Actor* CopyOf(const Theirs& a_entry)
		{
			const auto actor = a_entry.formId ? RE::TESForm::GetFormByID<RE::Actor>(a_entry.formId) : nullptr;
			return actor && !actor->IsDeleted() ? actor : nullptr;
		}

		void DropCopy(std::uint32_t a_netId, Theirs& a_entry, bool a_keepCorpse)
		{
			if (const auto actor = CopyOf(a_entry)) {
				// A corpse stays where it fell (with its loot); it is just no longer shared.
				if (a_keepCorpse && actor->IsDead(false)) {
					a_entry.finished = true;
				} else {
					actor->Disable();
					actor->SetDelete(true);
					// Deleting one whose cell is not loaded doesn't always take; if it shows up
					// again it is deleted again rather than taken for an actor of ours.
					dropped[a_entry.formId] = a_entry.handle;
				}
				++copiesDropped;
			}
			Unmap(a_netId);
			a_entry.formId = 0;
		}

		void MakeCopy(std::uint32_t a_netId, Theirs& a_entry, RE::TESObjectCELL* a_cell)
		{
			const auto npc = RE::TESForm::GetFormByID<RE::TESNPC>(a_entry.spawn.base);
			if (!npc) {
				a_entry.unusable = true;
				REX::WARN("Spawned: {:08X} is made from {:08X}, which is not an NPC here", a_netId, a_entry.spawn.base);
				return;
			}
			RE::NEW_REFR_DATA data;
			data.location = { a_entry.spawn.x, a_entry.spawn.y, a_entry.spawn.z };
			data.direction = { 0.0f, 0.0f, a_entry.spawn.heading };
			data.object = npc;
			data.interior = a_cell->IsInterior() ? a_cell : nullptr;
			data.world = a_cell->IsInterior() ? nullptr : a_cell->worldSpace;
			data.clearStillLoadingFlag = true;

			const auto handle = RE::TESDataHandler::GetSingleton()->CreateReferenceAtLocation(data);
			const auto ref = handle.get();
			const auto actor = ref ? ref->As<RE::Actor>() : nullptr;
			if (!actor) {
				a_entry.unusable = true;
				REX::ERROR("Spawned: could not make a copy of {:08X} (base {:08X})", a_netId, a_entry.spawn.base);
				return;
			}
			a_entry.formId = actor->GetFormID();
			a_entry.handle = handle;
			a_entry.outfitAt = Clock::now() + 1500ms;  // once the game has finished setting it up (see KeepTheirs)
			a_entry.outfitted = false;
			Map(a_netId, a_entry.formId);
			++copiesMade;
			REX::INFO("Spawned: {:08X} (base {:08X}, player {}) is {:08X} here", a_netId, a_entry.spawn.base, Protocol::SpawnedIdCreator(a_netId), a_entry.formId);
		}

		void Withdraw(std::uint32_t a_netId)
		{
			Unmap(a_netId);
			outgoing.push_back(Protocol::EncodeDespawn({ a_netId }, Protocol::MessageType::kReportDespawn));
			++withdrawn;
		}

		void KeepMine(Clock::time_point a_now)
		{
			for (auto it = mine.begin(); it != mine.end();) {
				const auto actor = RE::TESForm::GetFormByID<RE::Actor>(it->second.formId);
				// (An unloaded runtime actor keeps its 3D pointer, so that alone doesn't say it is here.)
				const auto player = RE::PlayerCharacter::GetSingleton();
				const bool here = actor && player && !actor->IsDeleted() && !actor->IsDisabled() && actor->Get3D() && SpaceOf(actor) == SpaceOf(player) &&
				                  actor->data.location.GetDistance(player->data.location) < DROP_BEYOND;
				if (here) {
					it->second.missingSince.reset();
					++it;
					continue;
				}
				if (!it->second.missingSince) {
					it->second.missingSince = a_now;
				}
				// Someone else's game runs their copy of it (we walked away from the fight): it lives on there.
				const auto owner = NpcSync::Owner(it->first);
				if (a_now - *it->second.missingSince < MISSING_FOR || (owner != 0 && owner != localId)) {
					++it;
					continue;
				}
				Withdraw(it->first);
				it = mine.erase(it);
			}
		}

		void KeepTheirs(Clock::time_point a_now)
		{
			const auto player = RE::PlayerCharacter::GetSingleton();
			const auto cell = player ? player->GetParentCell() : nullptr;
			if (!cell || Story::InOpening()) {
				return;
			}
			const auto space = SpaceOf(player);
			for (auto& [id, entry] : theirs) {
				const bool sameSpace = std::pair{ entry.spawn.cell, entry.spawn.worldspace } == space;
				const float distance = player->data.location.GetDistance({ entry.spawn.x, entry.spawn.y, entry.spawn.z });
				if (entry.formId != 0) {
					const auto actor = CopyOf(entry);
					// Changing what a brand-new actor carries while the game is still loading it, and
					// saving right then, crashed the game: wait until it is fully there.
					if (actor && !entry.outfitted && a_now >= entry.outfitAt && actor->Get3D() && a_now >= holdUntil) {
						entry.outfitted = true;
						if (!actor->IsDead(false)) {
							Outfit(actor, entry.spawn.items);
						}
					}
					if (!actor) {
						Unmap(id);  // the game removed it
						entry.formId = 0;
					} else if ((!sameSpace || distance > DROP_BEYOND) && !actor->IsDead(false) && NpcSync::Owner(id) != localId) {
						DropCopy(id, entry, false);
					}
					continue;
				}
				if (!entry.unusable && !entry.finished && sameSpace && distance < CREATE_WITHIN && a_now >= holdUntil) {
					MakeCopy(id, entry, cell);
				}
			}
		}
	}

	std::uint32_t ToNet(std::uint32_t a_formId)
	{
		if ((a_formId >> 24) != 0xFF) {
			return a_formId;
		}
		std::scoped_lock l{ lock };
		const auto       it = netByForm.find(a_formId);
		return it != netByForm.end() ? it->second : a_formId;
	}

	std::uint32_t IdOf(const RE::TESObjectREFR* a_ref)
	{
		return a_ref ? ToNet(a_ref->GetFormID()) : 0;
	}

	std::uint32_t ToLocal(std::uint32_t a_netId)
	{
		if (!Protocol::IsSpawnedId(a_netId)) {
			return a_netId;
		}
		std::scoped_lock l{ lock };
		const auto       it = formByNet.find(a_netId);
		return it != formByNet.end() ? it->second : 0;
	}

	void SetLocalPlayer(std::uint32_t a_id)
	{
		localId = a_id;
	}

	bool Announce(RE::Actor* a_actor)
	{
		const auto formId = a_actor->GetFormID();
		if ((formId >> 24) != 0xFF) {
			return false;
		}
		if (ToNet(formId) != formId) {
			return true;
		}
		// A copy of someone else's actor that the loaded save contains is about to be removed; it
		// must not be taken for an actor of ours.
		if (std::ranges::find(fromSave, formId) != fromSave.end()) {
			return false;
		}
		if (const auto it = dropped.find(formId); it != dropped.end()) {
			if (it->second.get().get() == a_actor) {
				if (!a_actor->IsDeleted()) {
					a_actor->Disable();
					a_actor->SetDelete(true);
				}
				return false;
			}
			dropped.erase(it);  // the form ID belongs to a new actor now
		}
		if (localId == 0 || localId > Protocol::MAX_SPAWNED_CREATOR || mine.size() >= MAX_ANNOUNCED || counter >= Protocol::MAX_SPAWNED_COUNTER ||
			a_actor->IsPlayerRef() || Puppets::IsPuppet(a_actor) || a_actor->IsDead(false) || a_actor->IsDisabled() || !a_actor->Get3D() || !a_actor->GetParentCell()) {
			return false;
		}
		const auto base = ShareableBase(a_actor);
		if (base == 0) {
			return false;
		}
		Protocol::ActorSpawn spawn;
		spawn.netId = Protocol::MakeSpawnedId(localId, ++counter);
		spawn.base = base;
		std::tie(spawn.cell, spawn.worldspace) = SpaceOf(a_actor);
		spawn.x = a_actor->data.location.x;
		spawn.y = a_actor->data.location.y;
		spawn.z = a_actor->data.location.z;
		spawn.heading = a_actor->data.angle.z;
		spawn.items = Carried(a_actor);
		Map(spawn.netId, formId);
		mine[spawn.netId] = { formId, std::nullopt };
		outgoing.push_back(Protocol::Encode(spawn, Protocol::MessageType::kReportSpawn));
		++announced;
		REX::INFO("Spawned: announcing {:08X} (base {:08X}) as {:08X}", formId, base, spawn.netId);
		return true;
	}

	void Apply(const Protocol::ActorSpawn& a_spawn)
	{
		if (Protocol::SpawnedIdCreator(a_spawn.netId) == localId || mine.contains(a_spawn.netId)) {
			return;  // ours (the server repeats everything after a load)
		}
		const auto [it, added] = theirs.try_emplace(a_spawn.netId);
		if (added) {
			it->second.spawn = a_spawn;
		}
	}

	void ApplyDespawn(const std::vector<std::uint32_t>& a_ids)
	{
		for (const auto id : a_ids) {
			if (const auto it = theirs.find(id); it != theirs.end()) {
				DropCopy(id, it->second, true);
				theirs.erase(it);
			}
		}
	}

	void NoteState(const Protocol::ActorState& a_state)
	{
		if (const auto it = theirs.find(a_state.refId); it != theirs.end()) {
			auto& spawn = it->second.spawn;
			spawn.cell = a_state.cell;
			spawn.worldspace = a_state.worldspace;
			spawn.x = a_state.x;
			spawn.y = a_state.y;
			spawn.z = a_state.z;
			spawn.heading = a_state.heading;
		}
	}

	void Frame()
	{
		const auto now = Clock::now();
		if (localId == 0 || now < nextUpkeep) {
			return;
		}
		// We stood still (a loading screen): time that passed then doesn't count towards an actor
		// being gone, and the others need a moment to take over what we left behind.
		if (nextUpkeep != Clock::time_point{} && now - nextUpkeep > 1s) {
			for (auto& [id, entry] : mine) {
				entry.missingSince.reset();
			}
		}
		nextUpkeep = now + UPKEEP_INTERVAL;
		RemoveCopiesFromSave(now);
		KeepMine(now);
		KeepTheirs(now);
	}

	std::vector<std::vector<std::uint8_t>> TakeOutgoing()
	{
		return std::exchange(outgoing, {});
	}

	// Copies are not deleted for a save (deleting an actor the game is still setting up, right
	// before it writes the save, crashed it). They are listed in the co-save instead, and removed
	// when that save is loaded: by then they belong to a moment that is over.
	void OnBeforeSaveOrLoad()
	{
		inSave.clear();
		holdUntil = Clock::now() + HOLD_AFTER_SAVE;  // nothing is created or re-dressed around a save
		for (const auto& [id, entry] : theirs) {
			const auto actor = CopyOf(entry);
			if (actor && !actor->IsDead(false)) {
				inSave.push_back(entry.formId);
			}
		}
	}

	void SaveRecord(const F4SE::SerializationInterface* a_intfc)
	{
		const auto count = static_cast<std::uint32_t>(inSave.size());
		if (count == 0) {
			return;
		}
		if (!a_intfc->OpenRecord(COPIES_RECORD, 1) || !a_intfc->WriteRecordData(count)) {
			REX::ERROR("Spawned: failed to save the list of copies");
			return;
		}
		for (const auto id : inSave) {
			a_intfc->WriteRecordData(id);
		}
	}

	void LoadRecord(const F4SE::SerializationInterface* a_intfc, std::uint32_t a_length)
	{
		fromSave.clear();
		std::uint32_t count = 0;
		if (a_length < sizeof(count) || a_intfc->ReadRecordData(count) != sizeof(count) || count > (a_length - sizeof(count)) / sizeof(std::uint32_t)) {
			return;
		}
		for (std::uint32_t i = 0; i < count; ++i) {
			std::uint32_t id = 0;
			if (a_intfc->ReadRecordData(id) == sizeof(id) && (id >> 24) == 0xFF) {
				fromSave.push_back(id);
			}
		}
	}

	void RevertRecord()
	{
		fromSave.clear();
	}

	void OnGameLoaded()
	{
		removeFromSaveAt = Clock::now() + 2s;
		dropped.clear();  // form IDs mean something else in the loaded game
		// The loaded game has its own runtime actors, under form IDs that may now be someone else's.
		for (const auto& [id, entry] : mine) {
			Withdraw(id);
		}
		mine.clear();
		for (auto& [id, entry] : theirs) {
			Unmap(id);
			entry.formId = 0;
		}
		holdUntil = Clock::now() + HOLD_AFTER_SAVE;
	}

	void Reset()
	{
		for (auto& [id, entry] : theirs) {
			if (entry.formId != 0) {
				DropCopy(id, entry, true);
			}
		}
		theirs.clear();
		mine.clear();
		outgoing.clear();
		{
			std::scoped_lock l{ lock };
			netByForm.clear();
			formByNet.clear();
		}
		localId = 0;
	}

	std::string Describe()
	{
		const auto copies = std::ranges::count_if(theirs, [](const auto& a_entry) { return a_entry.second.formId != 0; });
		std::string out = std::format("spawned: mine={} theirs={} copies={} announced={} withdrawn={} made={} dropped={}", mine.size(), theirs.size(), copies, announced,
			withdrawn, copiesMade, copiesDropped);
		for (const auto& [id, entry] : mine) {
			out += std::format(" <{:08X}={:08X}>", id, entry.formId);
		}
		for (const auto& [id, entry] : theirs) {
			out += std::format(" <{:08X}={:08X}>", id, entry.formId);
		}
		return out;
	}
}

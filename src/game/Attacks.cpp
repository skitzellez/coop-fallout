#include "game/Attacks.h"

#include "Protocol.h"

namespace Attacks
{
	namespace
	{
		// A reference's IAnimationGraphManagerHolder base (see RE/T/TESObjectREFR.h) and the
		// NotifyAnimationGraphImpl slot in its vtable.
		constexpr std::size_t GRAPH_HOLDER_OFFSET = 0x48;
		constexpr std::size_t NOTIFY_INDEX = 1;
		constexpr std::size_t MAX_PENDING = 64;

		using NotifyFn = bool (*)(RE::IAnimationGraphManagerHolder*, const RE::BSFixedString&);
		NotifyFn originalPlayerNotify = nullptr;
		NotifyFn originalActorNotify = nullptr;

		std::mutex           lock;
		std::vector<Started> pending;

		std::atomic<std::uint32_t> reported{ 0 };
		std::uint32_t              received = 0;
		std::uint32_t              played = 0;
		std::string                lastPlayed;

		void Record(std::uint32_t a_refId, const char* a_name)
		{
			std::scoped_lock l{ lock };
			if (pending.size() < MAX_PENDING) {
				pending.push_back({ a_refId, a_name });
				++reported;
			}
		}

		bool OnPlayerNotify(RE::IAnimationGraphManagerHolder* a_this, const RE::BSFixedString& a_event)
		{
			const bool accepted = originalPlayerNotify(a_this, a_event);
			if (accepted && a_event.c_str() && IsAttackTrigger(a_event.c_str())) {
				Record(0, a_event.c_str());
			}
			return accepted;
		}

		// NPCs, stand-ins and mirrored NPCs share one class; only NPCs from a plugin file can be
		// named to other players, and the session only passes on those this game runs.
		bool OnActorNotify(RE::IAnimationGraphManagerHolder* a_this, const RE::BSFixedString& a_event)
		{
			const bool accepted = originalActorNotify(a_this, a_event);
			if (accepted && a_event.c_str() && IsAttackTrigger(a_event.c_str())) {
				const auto actor = reinterpret_cast<RE::Actor*>(reinterpret_cast<std::uintptr_t>(a_this) - GRAPH_HOLDER_OFFSET);
				if (const auto id = actor->GetFormID(); Protocol::IsShareableRef(id)) {
					Record(id, a_event.c_str());
				}
			}
			return accepted;
		}

		std::uintptr_t HolderVtable(RE::Actor* a_actor)
		{
			return *reinterpret_cast<std::uintptr_t*>(reinterpret_cast<std::uintptr_t>(a_actor) + GRAPH_HOLDER_OFFSET);
		}

		NotifyFn Hook(std::uintptr_t a_vtable, NotifyFn a_replacement)
		{
			const auto slot = a_vtable + sizeof(void*) * NOTIFY_INDEX;
			const auto original = *reinterpret_cast<NotifyFn*>(slot);
			REL::WriteSafeData(slot, reinterpret_cast<std::uintptr_t>(a_replacement));
			return original;
		}
	}

	bool IsAttackTrigger(std::string_view a_name)
	{
		if (a_name.size() < 6 || a_name.size() > Protocol::MAX_TRIGGER_LENGTH) {
			return false;
		}
		std::string name{ a_name };
		std::ranges::transform(name, name.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
		// Paired kill moves need both actors in step; they are not replayed.
		if (name.starts_with("pa_") || !name.contains("attack")) {
			return false;
		}
		// "attackStart", "attackStartAuto", "attackStop", "attackRelease"...: firing a gun, which
		// WeaponFire replays per shot. "attackStart_Bite1" and the like are creature moves.
		if (name.starts_with("attack")) {
			return name.starts_with("attackstart_");
		}
		return true;
	}

	void Install()
	{
		const auto player = RE::PlayerCharacter::GetSingleton();
		if (!player || originalPlayerNotify) {
			return;
		}
		const auto vtable = HolderVtable(player);
		originalPlayerNotify = Hook(vtable, &OnPlayerNotify);
		REX::INFO("Attacks: hooked player animation triggers (vtable {:X})", vtable);
	}

	void InstallForNpcs(RE::Actor* a_npc)
	{
		const auto player = RE::PlayerCharacter::GetSingleton();
		if (originalActorNotify || !originalPlayerNotify || !a_npc || !player || a_npc == player) {
			return;
		}
		const auto vtable = HolderVtable(a_npc);
		if (vtable == HolderVtable(player)) {
			return;
		}
		originalActorNotify = Hook(vtable, &OnActorNotify);
		REX::INFO("Attacks: hooked NPC animation triggers (vtable {:X})", vtable);
	}

	std::vector<Started> Take()
	{
		std::scoped_lock l{ lock };
		return std::exchange(pending, {});
	}

	void Play(RE::Actor* a_actor, const std::string& a_trigger)
	{
		++received;
		if (!a_actor || a_actor->IsDead(false) || !a_actor->Get3D() || !IsAttackTrigger(a_trigger)) {
			return;
		}
		if (static_cast<RE::IAnimationGraphManagerHolder*>(a_actor)->NotifyAnimationGraphImpl(RE::BSFixedString{ a_trigger.c_str() })) {
			++played;
			lastPlayed = a_trigger;
		}
	}

	std::string Describe()
	{
		return std::format("attacks: reported={} received={} played={} last='{}'", reported.load(), received, played, lastPlayed);
	}
}

#include "game/SecondDog.h"

#include "Text.h"
#include "game/ActivateWatch.h"
#include "game/Companions.h"
#include "game/ConsoleQueue.h"
#include "game/Dialogue.h"
#include "game/Hud.h"
#include "game/NpcNaming.h"
#include "game/Papyrus.h"
#include "game/RadiantSync.h"
#include "game/SaveGuard.h"
#include "game/SecondDogRules.h"

namespace SecondDog
{
	namespace
	{
		using Clock = std::chrono::steady_clock;
		using Flag = RE::BSShaderProperty::EShaderPropertyFlag;

		constexpr auto          LOOK_INTERVAL = std::chrono::milliseconds(250);
		constexpr std::uint32_t MAX_TRIES = 8;  // a coat that doesn't take (a file of ours missing) is left at that
		constexpr float         BEHIND = 160.0f;
		constexpr float         NEAR = 1500.0f;  // one as close walks up by itself

		// Swaps a loaded model's materials, by their names, for those a swap form lists (+256060, ID 2189271, over each of its
		// shapes +256390, ID 2189278): what the engine does for a reference with a material swap. The two numbers are a colour
		// index and an alpha to set, each FLT_MAX for none; the last is a list to load into instead of loading at once.
		constexpr REL::ID APPLY_SWAP{ 2189271 };

		SecondDogRules::Gift gift;
		RE::BGSMaterialSwap* coat = nullptr;
		bool                 coatTried = false;
		Clock::time_point    lastLook{};
		std::uint32_t        coats = 0, given = 0, called = 0, talks = 0;
		constexpr std::uint32_t MAX_ASKS = 5;
		constexpr auto          ASK_AGAIN = std::chrono::seconds(3);
		struct Coming
		{
			std::uint32_t     dog = 0;
			std::uint32_t     asks = 0;
			Clock::time_point next{};
			std::uint32_t     held = 0;
		};
		Coming coming;
		struct Tried
		{
			const void*   model = nullptr;
			std::uint32_t times = 0;
		};
		std::map<std::uint32_t, Tried> tried;
		// For WithUs, noted at each look: the dog in our slot, and whether Dogmeat is a friend's.
		std::atomic<std::uint32_t> inSlot{ 0 };
		std::atomic<bool>          dogmeatTheirs{ false };

		// The swap form, made once in memory: it is in no plugin, has no id and no save knows of it.
		RE::BGSMaterialSwap* Coat()
		{
			if (!coatTried) {
				coatTried = true;
				const auto factory = RE::IFormFactory::GetFormFactories()[std::to_underlying(RE::ENUM_FORM_ID::kMSWP)];
				const auto form = factory ? factory->DoCreate() : nullptr;
				coat = form ? form->As<RE::BGSMaterialSwap>() : nullptr;
				if (coat) {
					for (const auto& swap : SecondDogRules::COAT) {
						RE::BGSMaterialSwap::Entry entry;
						entry.swapMaterial = RE::BSFixedString{ swap.ours };
						entry.colorRemappingIndex = std::numeric_limits<float>::max();
						coat->swapMap.emplace(RE::BSFixedString{ swap.theirs }, entry);
					}
				} else {
					REX::WARN("SecondDog: no material swap could be made; a second dog looks like Dogmeat");
				}
			}
			return coat;
		}

		// Whether a shape of the model still has Dogmeat's own fur. Ours is told by the colour strip its material turns on.
		bool Bare(RE::NiAVObject* a_model)
		{
			bool bare = false;
			RE::BSVisit::TraverseScenegraphGeometries(a_model, [&](RE::BSGeometry* a_shape) {
				const auto shader = a_shape ? static_cast<RE::BSShaderProperty*>(a_shape->properties[1].get()) : nullptr;
				if (shader && shader->name.c_str() && SecondDogRules::Wears(shader->name.c_str()) && !shader->flags.all(Flag::kGrayscaleToPaletteColor)) {
					bare = true;
					return RE::BSVisitControl::kStop;
				}
				return RE::BSVisitControl::kContinue;
			});
			return bare;
		}

		bool SecondDogRef(RE::Actor* a_actor)
		{
			const auto base = a_actor && !a_actor->IsDeleted() ? a_actor->GetObjectReference() : nullptr;
			return base && SecondDogRules::Is(a_actor->GetFormID(), base->GetFormID());
		}

		void PutCoat(RE::Actor* a_dog)
		{
			// Its name, in each game by itself as the coat is: a friend's copy has its base's until then.
			if (const auto name = NpcNaming::Read(a_dog); name && name->empty()) {
				(void)NpcNaming::Put(a_dog, Text::Get("dog.name"));
			}
			const auto model = a_dog->Get3D();
			if (!model || !Bare(model)) {
				return;
			}
			auto& look = tried[a_dog->GetFormID()];
			if (look.model != model) {
				look = { model, 0 };
			}
			if (look.times >= MAX_TRIES || !Coat()) {
				return;
			}
			++look.times;
			using swap_t = void(RE::NiAVObject*, RE::BGSMaterialSwap*, float, float, void*);
			static REL::Relocation<swap_t> swap{ APPLY_SWAP };
			swap(model, coat, std::numeric_limits<float>::max(), std::numeric_limits<float>::max(), nullptr);
			const bool on = !Bare(model);
			if (on) {
				++coats;
			}
			if (on || look.times == MAX_TRIES) {
				REX::INFO("SecondDog: {:08X}'s silver coat {} (try {})", a_dog->GetFormID(), on ? "is on" : "doesn't take; are the mod's files in Data?", look.times);
			}
		}

		RE::TESObjectREFR* TalkDog(RE::TESQuest* a_quest)
		{
			return a_quest ? a_quest->GetAliasedRef(SecondDogRules::DOGMEAT_ALIAS).get().get() : nullptr;
		}

		RE::TESQuest* DogQuest()
		{
			return RE::TESForm::GetFormByID<RE::TESQuest>(SecondDogRules::DOGMEAT_QUEST);
		}

		// Puts the dog our player looks at where the talk's scene finds its actor (SecondDogRules::TalksTo). Never in a talk.
		void WatchTalk(RE::TESObjectREFR* a_inSlot)
		{
			const auto quest = DogQuest();
			const auto now = TalkDog(quest);
			const auto topics = Dialogue::TopicManager();
			if (!now || !topics || topics->menuOpen || Dialogue::Holds(now)) {
				return;
			}
			std::uint32_t aimed = 0;
			if (const auto target = ActivateWatch::CrosshairTarget(); target && *target) {
				const auto actor = (*target)->As<RE::Actor>();
				if (actor && (actor->GetFormID() == SecondDogRules::DOGMEAT || (SecondDogRef(actor) && !SaveGuard::Placed(actor)))) {
					aimed = actor->GetFormID();
				}
			}
			const auto want = SecondDogRules::TalksTo(aimed, a_inSlot ? a_inSlot->GetFormID() : 0, now->GetFormID());
			if (want != now->GetFormID() && RadiantSync::ForceAliasRefNow(quest, SecondDogRules::DOGMEAT_ALIAS, want)) {
				++talks;
			}
		}

		// Our own second dog, wherever it is: made persistent, so the game knows it by its id in any cell. None that is our
		// copy of a friend's.
		RE::Actor* Ours()
		{
			const auto& [map, lock] = RE::TESForm::GetAllForms();
			const RE::BSAutoReadLock l{ lock };
			if (map) {
				for (const auto& [id, form] : *map) {
					if ((id >> 24) != 0xFF || !form) {
						continue;
					}
					const auto actor = form->As<RE::Actor>();
					if (SecondDogRef(actor) && !actor->IsDead(false) && !SaveGuard::Placed(actor)) {
						return actor;
					}
				}
			}
			return nullptr;
		}

		RE::NiPoint3 Behind(RE::PlayerCharacter* a_player)
		{
			auto at = a_player->data.location;
			at.x -= std::sin(a_player->data.angle.z) * BEHIND;
			at.y -= std::cos(a_player->data.angle.z) * BEHIND;
			return at;
		}

		RE::Actor* Make(RE::PlayerCharacter* a_player)
		{
			const auto base = RE::TESForm::GetFormByID<RE::TESNPC>(SecondDogRules::DOGMEAT_BASE);
			const auto cell = a_player->GetParentCell();
			if (!base || !cell) {
				return nullptr;
			}
			RE::NEW_REFR_DATA data;
			data.location = Behind(a_player);
			data.direction = { 0.0f, 0.0f, a_player->data.angle.z };
			data.object = base;
			data.interior = cell->IsInterior() ? cell : nullptr;
			data.world = cell->IsInterior() ? nullptr : cell->worldSpace;
			data.forcePersist = true;
			data.clearStillLoadingFlag = true;
			const auto ref = RE::TESDataHandler::GetSingleton()->CreateReferenceAtLocation(data).get();
			return ref ? ref->As<RE::Actor>() : nullptr;
		}

		// FollowersScript.SetDogmeatCompanion with the dog: it takes any actor of Dogmeat's race (with another it takes
		// Dogmeat), and does all a recruit of him does: the slot, the teammate, following. By the console's own call: an
		// actor packed by us into the script's argument reached it as none (in a game, 2026-12-26; Companions.cpp's Dismiss
		// met the same), the console's does not.
		void Recruit(std::uint32_t a_dog)
		{
			ConsoleQueue::Run(std::format("cqf Followers \"FollowersScript.SetDogmeatCompanion\" {:08X}", a_dog));
		}

		// ObjectReference.MoveTo our player: from any cell, loaded or not.
		bool Call(RE::Actor* a_dog, RE::PlayerCharacter* a_player)
		{
			const auto dog = Papyrus::BoundObject(a_dog, "ObjectReference", true);
			const auto player = Papyrus::BoundObject(a_player, "ObjectReference", true);
			const auto by = Behind(a_player);
			return dog && player && Papyrus::CallOn(dog, "MoveTo", [&](RE::BSScrapArray<RE::BSScript::Variable>& a_out) {
				a_out = RE::BSScrapArray<RE::BSScript::Variable>{ 5 };
				a_out[0] = player;
				a_out[1] = by.x - a_player->data.location.x;
				a_out[2] = by.y - a_player->data.location.y;
				a_out[3] = 0.0f;
				a_out[4] = true;  // turned as our player is
			});
		}

		// The dog that was given, asked into the slot until it is seen there: the call takes a few frames, and one made while
		// the scripts are busy can be lost. Somebody else in the slot is the player's choice: it is left at that.
		void Follow(Clock::time_point a_now)
		{
			if (coming.dog == 0 || a_now < coming.next) {
				return;
			}
			const auto holds = Companions::InDogmeatSlot();
			if (holds == coming.dog || (holds == 0 && coming.asks >= MAX_ASKS)) {
				REX::INFO("SecondDog: {:08X} {} (asked {} times)", coming.dog, holds != 0 ? "follows us" : "did not come", coming.asks);
				coming = {};
				return;
			}
			if (!Companions::SlotsFree()) {
				coming.next = a_now + ASK_AGAIN;
				if (++coming.held > MAX_ASKS) {
					coming = {};
				}
				return;
			}
			++coming.asks;
			coming.next = a_now + ASK_AGAIN;
			Recruit(coming.dog);
		}

		void Give(RE::PlayerCharacter* a_player)
		{
			auto       dog = Ours();
			const bool made = !dog;
			if (dog) {
				const auto cell = dog->GetParentCell();
				if (!cell || !dog->Get3D() || dog->data.location.GetDistance(a_player->data.location) > NEAR) {
					(void)Call(dog, a_player);
				}
			} else {
				dog = Make(a_player);
			}
			if (!dog) {
				REX::WARN("SecondDog: no dog could be made here");
				return;
			}
			coming = { dog->GetFormID(), 0, {} };
			++(made ? given : called);
			REX::INFO("SecondDog: {:08X} {} our dog, as Dogmeat is a friend's", dog->GetFormID(), made ? "made," : "is called again,");
			Hud::NotifyToRead(Text::Get(made ? "dog.new" : "dog.back"));
		}
	}

	void Ask() { gift.Ask(Clock::now()); }
	bool Asked() { return gift.Asked(); }

	bool Chosen()
	{
		const auto ref = TalkDog(DogQuest());
		const auto dog = ref ? ref->As<RE::Actor>() : nullptr;
		return SecondDogRef(dog) && !dog->IsDead(false);
	}

	bool WithUs(RE::Actor* a_actor)
	{
		const auto base = a_actor ? a_actor->GetObjectReference() : nullptr;
		if (!base || base->GetFormID() != SecondDogRules::DOGMEAT_BASE) {
			return true;
		}
		const auto id = a_actor->GetFormID();
		return SecondDogRules::WithUs(id, id == SecondDogRules::DOGMEAT && dogmeatTheirs, inSlot);
	}

	void Frame()
	{
		const auto now = Clock::now();
		if (now - lastLook < LOOK_INTERVAL || !Companions::AliasesReadable()) {
			return;
		}
		lastLook = now;
		if (const auto lists = RE::ProcessLists::GetSingleton()) {
			for (const auto& handle : lists->highActorHandles) {
				if (const auto actor = handle.get(); SecondDogRef(actor.get())) {
					PutCoat(actor.get());
				}
			}
		}
		const auto slot = Companions::InDogmeatSlot();
		inSlot = slot;
		dogmeatTheirs = Companions::FollowsFriend(SecondDogRules::DOGMEAT);
		WatchTalk(slot != 0 ? SaveGuard::LookUp(slot) : nullptr);
		if (!gift.Asked() && coming.dog == 0 && SecondDogRules::WrongDog(slot, Chosen(), Companions::FollowsFriend(SecondDogRules::DOGMEAT))) {
			const auto dog = TalkDog(DogQuest())->GetFormID();
			REX::INFO("SecondDog: {:08X} was asked along, and the game took Dogmeat: he goes home and it comes", dog);
			ConsoleQueue::Run("cqf Followers \"FollowersScript.DismissDogmeatCompanion\" 0 1");
			coming = { dog, 0, now + SecondDogRules::Gift::SETTLE };
		}
		if (gift.Asked() && gift.Due(now, Companions::SlotsFree())) {
			Give(RE::PlayerCharacter::GetSingleton());
		}
		Follow(now);
	}

	void OnGameLoaded()
	{
		gift.Drop();
		inSlot = 0;
		dogmeatTheirs = false;
		coming = {};
		tried.clear();
	}

	std::string Describe()
	{
		return std::format("secondDog coats={} given={} called={} talks={} asked={}", coats, given, called, talks, gift.Asked());
	}
}

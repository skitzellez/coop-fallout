// Copyright (c) 2026 Skitzelles - part of COOP Fallout, a fork of F4Multiplayer (github.com/Jolley71717/F4Multiplayer).
// GPL-3.0-or-later with the Modding and Linking exceptions; see LICENSE and EXCEPTIONS.

#include "game/Attacks.h"

#include "game/Spawned.h"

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

		std::mutex               triggerLock;
		std::vector<std::string> playerTriggers;

		bool OnPlayerNotify(RE::IAnimationGraphManagerHolder* a_this, const RE::BSFixedString& a_event)
		{
			const bool accepted = originalPlayerNotify(a_this, a_event);
			if (a_event.c_str()) {
				std::scoped_lock l{ triggerLock };
				if (playerTriggers.size() < 300) {
					playerTriggers.push_back(accepted ? std::string{ a_event.c_str() } : std::format("({})", a_event.c_str()));
				}
			}
			if (accepted && a_event.c_str() && IsSharedTrigger(a_event.c_str())) {
				Record(0, a_event.c_str());
			}
			return accepted;
		}

		// NPCs, stand-ins and mirrored NPCs share one class; only NPCs from a plugin file can be
		// named to other players, and the session only passes on those this game runs.
		std::atomic<std::uint32_t> watchedActor{ 0 };

		bool OnActorNotify(RE::IAnimationGraphManagerHolder* a_this, const RE::BSFixedString& a_event)
		{
			const bool accepted = originalActorNotify(a_this, a_event);
			if (const auto watched = watchedActor.load(); watched != 0 && a_event.c_str() &&
				reinterpret_cast<RE::Actor*>(reinterpret_cast<std::uintptr_t>(a_this) - GRAPH_HOLDER_OFFSET)->GetFormID() == watched) {
				std::scoped_lock l{ triggerLock };
				if (playerTriggers.size() < 300) {
					playerTriggers.push_back(accepted ? std::string{ a_event.c_str() } : std::format("({})", a_event.c_str()));
				}
			}
			if (accepted && a_event.c_str() && IsSharedTrigger(a_event.c_str())) {
				const auto actor = reinterpret_cast<RE::Actor*>(reinterpret_cast<std::uintptr_t>(a_this) - GRAPH_HOLDER_OFFSET);
				if (const auto id = Spawned::IdOf(actor); Protocol::IsShareableRef(id)) {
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
		// Feral ghouls and other melee creatures swing with "meleeStart_3" and the like.
		if (name.starts_with("meleestart")) {
			return true;
		}
		if (name.starts_with("pa_")) {
			return false;
		}
		// Creature moves that don't have "attack" in their name (mole rats, bugs, hounds...).
		static constexpr std::array CREATURE_MOVES{ "bite"sv, "lunge"sv, "swipe"sv, "claw"sv, "pounce"sv, "leap"sv, "charge"sv, "slam"sv, "spit"sv, "burrow"sv,
			"tunnel"sv, "emerge"sv, "ambush"sv, "sting"sv };
		if (!name.contains("attack")) {
			return std::ranges::any_of(CREATURE_MOVES, [&](std::string_view a_move) { return name.contains(a_move); });
		}
		// "attackStart", "attackStartAuto", "attackStop", "attackRelease"...: firing a gun, which
		// WeaponFire replays per shot. "attackStart_Bite1" and the like are creature moves.
		if (name.starts_with("attack")) {
			return name.starts_with("attackstart_");
		}
		return true;
	}

	bool IsSharedTrigger(std::string_view a_name)
	{
		if (IsAttackTrigger(a_name)) {
			return true;
		}
		if (a_name.size() < 4 || a_name.size() > Protocol::MAX_TRIGGER_LENGTH) {
			return false;
		}
		std::string name{ a_name };
		std::ranges::transform(name, name.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
		// How an actor carries itself between attacks: turning on the spot, walk/run/sprint/sneak
		// changes, combat idles, the blend controls of the walk cycle, reloading, staggering.
		// Without these a copy's animation graph drifts away from the real actor's and then refuses
		// to start walking: it slides.
		static constexpr std::array PREFIXES{ "turn"sv, "walk"sv, "run"sv, "sprint"sv, "sneak"sv, "dyn_"sv, "cyclic"sv, "reload"sv, "stagger"sv, "hitflinch"sv, "hitreaction"sv,
			// Four-legged creatures change gait with "ToWalkForward", "ToTrotForward", "ToRunForward"...
			"towalk"sv, "totrot"sv, "torun"sv, "tosprint"sv, "toidle"sv, "idlestop"sv };
		return std::ranges::any_of(PREFIXES, [&](std::string_view a_prefix) { return name.starts_with(a_prefix); });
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
		if (!a_actor || a_actor->IsDead(false) || !a_actor->Get3D() || !IsSharedTrigger(a_trigger)) {
			return;
		}
		const auto graph = static_cast<RE::IAnimationGraphManagerHolder*>(a_actor);
		bool       ok = graph->NotifyAnimationGraphImpl(RE::BSFixedString{ a_trigger.c_str() });
		if (!ok && a_trigger == "hitFlinchStart") {
			// The light flinch is refused in some stances; the fuller hit reaction is accepted in more.
			static const RE::BSFixedString reaction{ "hitReactionStart" };
			ok = graph->NotifyAnimationGraphImpl(reaction);
		}
		if (ok) {
			++played;
			lastPlayed = a_trigger;
		}
	}

	void WatchTriggers(std::uint32_t a_refId)
	{
		watchedActor = a_refId;
	}

	std::string TakePlayerTriggers()
	{
		std::scoped_lock l{ triggerLock };
		std::string      out;
		for (const auto& name : playerTriggers) {
			out += name + " ";
		}
		playerTriggers.clear();
		return out.empty() ? "none" : out;
	}

	std::string Describe()
	{
		return std::format("attacks: reported={} received={} played={} last='{}'", reported.load(), received, played, lastPlayed);
	}
}

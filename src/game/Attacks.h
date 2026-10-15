// Copyright (c) 2026 Skitzelles - part of COOP Fallout, a fork of F4Multiplayer (github.com/Jolley71717/F4Multiplayer).
// GPL-3.0-or-later with the Modding and Linking exceptions; see LICENSE and EXCEPTIONS.

#pragma once

// Melee and creature attacks: swings, bites, slams, gun bashes. (Gunshots are WeaponFire's.)
// The game starts every attack by sending its animation graph a trigger event whose name depends
// on the creature and the move ("meleeattackStart", "attackStart_Bite1", ...). The game that runs
// an actor reports the trigger, and the others send the same one to their copy, so it plays the
// same move. Copies deal no damage (see Puppets): hits arrive through the session.
namespace Attacks
{
	// Hooks the player's animation graph triggers. No-op once hooked.
	void Install();

	// Hooks the triggers of every other actor (NPCs share one class). No-op once hooked.
	void InstallForNpcs(RE::Actor* a_npc);

	struct Started
	{
		std::uint32_t refId = 0;  // 0 = the player
		std::string   trigger;
	};

	// Attacks started since the last call. Any thread hooks; main thread takes.
	[[nodiscard]] std::vector<Started> Take();

	// Plays an attack on a stand-in or mirrored NPC. Main thread only.
	void Play(RE::Actor* a_actor, const std::string& a_trigger);

	// Whether a graph event name starts a melee or creature attack.
	[[nodiscard]] bool IsAttackTrigger(std::string_view a_name);

	// ... or is one of the movement and stance triggers that are passed on the same way.
	[[nodiscard]] bool IsSharedTrigger(std::string_view a_name);

	std::string Describe();

	// Debugging: every animation trigger the game sent the player's graph since the last call
	// ("name" accepted, "(name)" refused).
	std::string TakePlayerTriggers();

	// Debugging: also log the triggers sent to this actor (0 = the player only).
	void WatchTriggers(std::uint32_t a_refId);
}

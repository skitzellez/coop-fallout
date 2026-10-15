// Copyright (c) 2026 Skitzelles - part of COOP Fallout, a fork of F4Multiplayer (github.com/Jolley71717/F4Multiplayer).
// GPL-3.0-or-later with the Modding and Linking exceptions; see LICENSE and EXCEPTIONS.

#pragma once

#include "Protocol.h"

// Actors the game creates while playing (random encounters, scripted spawns, console spawns)
// have form IDs that differ per game, so they are shared under network IDs instead: the game
// that created one announces it, and every other game makes its own copy and maps the network
// ID to it. From then on the copy is an NPC like any other to the rest of the plugin (one game
// runs its AI, the others mirror it), as long as IDs are translated on the way in and out.
namespace Spawned
{
	// The ID a reference goes by on the network: its form ID, or its network ID if it is a
	// shared runtime actor. A runtime reference that isn't shared keeps its (unshareable) form ID.
	[[nodiscard]] std::uint32_t ToNet(std::uint32_t a_formId);
	[[nodiscard]] std::uint32_t IdOf(const RE::TESObjectREFR* a_ref);

	// The local form ID for an ID from the network; 0 for a network ID with no copy here.
	[[nodiscard]] std::uint32_t ToLocal(std::uint32_t a_netId);

	template <class T>
	[[nodiscard]] T* Find(std::uint32_t a_netId)
	{
		const auto local = ToLocal(a_netId);
		return local ? RE::TESForm::GetFormByID<T>(local) : nullptr;
	}

	void SetLocalPlayer(std::uint32_t a_id);

	// A loaded runtime actor of ours that the others don't know yet: announces it. Returns
	// whether it is shared now.
	bool Announce(RE::Actor* a_actor);

	void Apply(const Protocol::ActorSpawn& a_spawn);
	void ApplyDespawn(const std::vector<std::uint32_t>& a_ids);
	void NoteState(const Protocol::ActorState& a_state);  // where an announced actor is now

	void Frame();
	[[nodiscard]] std::vector<std::vector<std::uint8_t>> TakeOutgoing();

	void OnBeforeSaveOrLoad();  // notes which copies the save will contain
	// The co-save lists the copies a save contains, so loading it can remove them.
	void SaveRecord(const F4SE::SerializationInterface* a_intfc);
	void LoadRecord(const F4SE::SerializationInterface* a_intfc, std::uint32_t a_length);
	void RevertRecord();
	void OnGameLoaded();        // the actors we announced belonged to the game before the load
	void Reset();               // left the session

	[[nodiscard]] std::string Describe();
}

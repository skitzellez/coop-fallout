#pragma once

#include <optional>

#include "game/StandInSeat.h"

// Furniture in the game's own terms, for the friends' stand-ins (RemotePlayers) and the NPCs' copies (NpcSeats) alike:
// what an actor sits in, and which of our references is the seat another game names. The rules are StandInSeat.h's.
namespace Seats
{
	// The furniture an actor uses, as StandInSeat::Tell takes it.
	[[nodiscard]] StandInSeat::Own OwnOf(RE::Actor* a_actor, bool a_powerArmor);

	// Furniture a_actor can be put in: enabled, its 3D in, a plain seat or bed, and in the cell or world a_actor is in.
	[[nodiscard]] bool Usable(RE::TESObjectREFR* a_ref, const RE::Actor* a_actor);

	// Our copy of the furniture another game names (StandInSeat::Pick), or none.
	[[nodiscard]] RE::NiPointer<RE::TESObjectREFR> Find(const Protocol::Seat& a_seat, const RE::Actor* a_actor);
}

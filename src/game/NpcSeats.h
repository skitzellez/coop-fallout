#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "game/ArmorFrames.h"
#include "Protocol.h"

// An NPC in a chair, on a couch or in a bed. The game that runs it names the furniture (Protocol::ActorSeat), and the
// other games put their copies in the same one, as they do a friend's stand-in (StandInSeat.h). Without it a copy was only
// carried to its owner's place: it stood in the middle of the bed or the chair its owner's NPC lay or sat in.
// Main thread.
namespace NpcSeats
{
	// How often the seats of the NPCs we run are said again, for a friend who came in range since.
	inline constexpr auto SAY_AGAIN = std::chrono::seconds(5);

	// The seat an NPC of ours uses, as the others are told: base 0 for none. Only once it is getting into it: on its walk
	// there its copies walk with it.
	[[nodiscard]] Protocol::ActorSeat Of(std::uint32_t a_id, RE::Actor* a_actor);

	// Said by the game that runs them (a_owner of each, as we know it).
	void Heard(const Protocol::ActorSeat& a_seat, std::uint32_t a_owner);

	// One step for a copy we mirror. a_id: its session id; a_spot: where its owner's states put it; a_up: neither dead nor
	// down there.
	void Update(std::uint32_t a_id, std::uint32_t a_owner, RE::Actor* a_actor, const RE::NiPoint3& a_spot, bool a_up, ArmorFrames::PlayTime a_played);

	void Forget(std::uint32_t a_id);
	void Reset();

	[[nodiscard]] std::string Describe();                   // dev `net status`
	[[nodiscard]] std::string Describe(std::uint32_t a_id);  // dev `mirror <ref>`
}

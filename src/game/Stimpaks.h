#pragma once

#include "Protocol.h"

#include <cstdint>
#include <vector>

// A Stimpak of ours used on a friend beside us (the friend menu, iKeyTogether held). One of ours goes, and the friend's own
// game uses one on them, so it heals, mends limbs and counts their own perks as any Stimpak they use. Main thread only.
namespace Stimpaks
{
	// How many our player carries.
	[[nodiscard]] std::uint32_t Carried();
	// Whether one would help this friend now: up, hurt, and we have one.
	[[nodiscard]] bool Helps(std::uint32_t a_friend);
	void UseOn(std::uint32_t a_friend);

	// A friend used one of theirs on us (kStimpak).
	void Hear(const Protocol::Revive& a_from);

	// kReportStimpak: whom.
	[[nodiscard]] std::vector<Protocol::Revive> TakeOutgoing();
	void Reset();  // the session ended
}

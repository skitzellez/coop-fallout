#pragma once

#include <string>
#include <string_view>

// "Something is wrong here": a player's key (iKeyMark, F11) for what no log would show by itself. One press writes to our log
// where we are, what the crosshair is on, the NPCs around and who runs each, and the settlement's figures; saves a picture of our
// game beside the log; writes the bug report; and asks the friends for theirs (FriendReports.h), whose games write the same
// lines and picture at that moment. The mark's number is in every log. Also the troubles the game sees for itself
// (TroubleRules.h), as lines of the log alone. Main thread only.
namespace TroubleMark
{
	// Our player's key.
	void Press();

	// The state now, as lines of the log, and a picture. a_who: whose mark it is, for the log.
	void Snapshot(std::string_view a_who);

	// Every frame, in the world or not.
	void Frame();

	[[nodiscard]] std::string Describe();  // dev `mark status`
	[[nodiscard]] std::string Around(std::uint32_t a_actor);  // dev `mark around <ref>`: what stands in an NPC's way
}

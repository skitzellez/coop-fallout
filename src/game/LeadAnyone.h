#pragma once

#include <string>

// An NPC that leads the way ("follow me": Nick Valentine out of Vault 114 or to Kellogg's house) runs the engine's escort
// procedure, and stands still while its follower is far behind. The follower is the player, and its game knows one player
// only: with ours somewhere else and a friend at its heels, it stood still for the friend too. It now walks on while any of
// us is with it.
//
// BGSProcedureEscort's step on foot (+71BD90, ID 2210683) asks +71DD80 (ID 2210686) of each follower at +71C1F3: true to
// wait for it, which is once it has the longer way to the goal of the two and is past the package's wait distance (its
// seventh argument; 0: 200 or so). The same answer holds back the end of the walk.
// The NPC stays with the game that runs it, so its scene goes on: handed to the friend's game, whose own scene of it may be
// at another step, it walked back to where that scene wanted it (Nick to his office, 2026-12-26).
namespace LeadAnyone
{
	// At plugin load.
	void Install();

	// Each frame, on the main thread: where the friends' stand-ins are, for the engine's AI threads.
	void Update();
	void Reset();  // no friends any more

	[[nodiscard]] std::string Describe();
}

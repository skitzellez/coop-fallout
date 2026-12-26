#pragma once

#include <string>

// Friends' health bars over their heads: the name, and under it a bar that follows their health (green, amber, red, and
// "down" while they wait for help). A menu of the game's UI (F4MPHealthHud) with a movie of ours (ui/HealthHud), as the
// pings' marks are (UiPingHud): it doesn't pause the game, take input or show a cursor. bHealthBars turns it off.
namespace UiHealthHud
{
	// Once the game's data is loaded.
	void Register();

	// Main thread, every frame, after the stand-ins are placed.
	void Frame();

	// For the dev channel. Main thread.
	[[nodiscard]] std::string Describe();
}

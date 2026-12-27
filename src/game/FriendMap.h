#pragma once

#include "game/CompassGuide.h"
#include "game/FriendMapPlace.h"

#include <optional>
#include <string>
#include <string_view>

namespace Protocol
{
	struct PlayerState;
}

// Friends on the Pip-Boy's maps: each friend's mark (their color and shape, as on the compass) with their
// name, at their spot on the world map and, when they are near enough to be on it, the local map; a friend in an
// interior is shown on the world map at its way out, as the game shows the player. Drawn into the map page's own
// marker layer from inside the Pip-Boy menu's own update (its AdvanceMovie, hooked by its class's vtable: the menu is
// never looked up), where it moves and zooms with the map. Nothing of it is in the game's data or a save: the page
// goes with the menu, and the marks with the page. See FriendMapPlace.h for the sums, docs/DESIGN.md (Map).
namespace FriendMap
{
	// Main thread, each frame after RemotePlayers::Update: where each friend goes, while the Pip-Boy is up.
	void Frame();

	// Which way a friend is from where our player stands: their own spot, in our interior or our land; the door they went in
	// by, when we are outside; or the door of our interior on the way to them. None: another land, or no way known.
	struct Way
	{
		FriendMapPlace::Point at;
		CompassGuide::Where   where = CompassGuide::Where::kHere;
	};
	[[nodiscard]] std::optional<Way> WayTo(const Protocol::PlayerState& a_friend);  // main thread

	// Dev (friendmap): what the last update of each map found and drew; friend IDs, no names.
	[[nodiscard]] std::string Probe();

	// Dev (friendmap doors [cellHex]): the interiors' doors read afresh, and the way out of that interior (ours by default)
	// by its doors and by its location.
	[[nodiscard]] std::string DoorsProbe(std::string_view a_args);

	[[nodiscard]] std::string Describe();
}

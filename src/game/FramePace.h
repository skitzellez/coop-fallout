#pragma once

#include <algorithm>
#include <cstdint>

// The frame rate the player asks for (iFrameRate), as the number of screen refreshes each frame is shown for (the renderer's
// presentInterval). The engine picks the number so a frame rate never passes 60: 3 on a 144 Hz screen, 48 frames a second (a
// live session sat there, 2026-12-25). Its clock counts whole milliseconds, 8 at least and 166 at most to a frame (+165BA10),
// so it keeps time up to 125 frames a second and runs fast above: never more than MOST here. Free of the game, unit tested.
namespace FramePace
{
	constexpr std::uint32_t LEAST = 30;
	constexpr std::uint32_t MOST = 120;
	constexpr std::uint32_t LONGEST = 4;  // DXGI's longest interval

	// a_wanted: iFrameRate, 0 for the engine's own choice. a_refresh: the screen's rate in Hz, 0 when unknown. a_engines: the
	// engine's own number. The one to have: the fastest that is no faster than asked, or the engine's.
	constexpr std::uint32_t Interval(std::uint32_t a_wanted, std::uint32_t a_refresh, std::uint32_t a_engines)
	{
		if (a_wanted == 0 || a_refresh == 0 || a_engines == 0) {
			return a_engines;
		}
		const auto rate = std::clamp(a_wanted, LEAST, MOST);
		const auto needed = (a_refresh + rate - 1) / rate;
		// Past the longest interval the frame rate would be over what was asked: a screen that fast keeps the engine's own.
		return needed > LONGEST ? a_engines : (std::max)(needed, 1u);
	}
}

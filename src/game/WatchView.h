#pragma once

#include <array>
#include <cmath>

// Watching a friend: our player lies on the ground past the time a friend had to help, a friend plays on, and the game's
// bleed-out camera looks out of that friend's eyes until they help us up. Only the camera goes: our player lies where they
// fell. The numbers are kept free of the game so they can be tested; WatchView.cpp gives them to the camera.
namespace WatchView
{
	struct Point
	{
		float x = 0, y = 0, z = 0;
	};

	// The camera root's axes for a heading (radians, 0 north, clockwise as actors have it) and a pitch up (radians), as the
	// rows the engine's matrices keep them in: right, forward, up.
	[[nodiscard]] inline std::array<Point, 3> AxesOf(float a_heading, float a_pitch)
	{
		const float sh = std::sin(a_heading), ch = std::cos(a_heading), sp = std::sin(a_pitch), cp = std::cos(a_pitch);
		return { Point{ ch, -sh, 0.0f }, Point{ sh * cp, ch * cp, sp }, Point{ -sh * sp, -ch * sp, cp } };
	}

	// In front of the head's middle, so the stand-in's own face isn't in the picture.
	inline constexpr float AHEAD = 24.0f;
	inline constexpr float ABOVE = 4.0f;

	[[nodiscard]] inline Point Eyes(const Point& a_head, float a_heading)
	{
		return { a_head.x + std::sin(a_heading) * AHEAD, a_head.y + std::cos(a_heading) * AHEAD, a_head.z + ABOVE };
	}

	// The turn and the height follow over about this long: a friend's looks come some ten times a second, and a head bobs with
	// each step. Where the head is over the ground is taken as it is: a camera behind a running friend looks at their hair.
	inline constexpr float SETTLE_SECONDS = 0.10f;
	inline constexpr float JUMP = 400.0f;  // moved further than this at once: a door or a travel, no glide

	[[nodiscard]] inline float Share(float a_seconds) { return a_seconds > 0.0f ? 1.0f - std::exp(-a_seconds / SETTLE_SECONDS) : 0.0f; }

	// An angle some of the way to another, the short way round.
	[[nodiscard]] inline float TurnTo(float a_from, float a_to, float a_share)
	{
		constexpr float WHOLE = 6.28318530718f;
		return a_from + std::remainder(a_to - a_from, WHOLE) * a_share;
	}

	struct View
	{
		Point at;
		float heading = 0;
		float pitch = 0;
	};

	[[nodiscard]] inline View Follow(const View& a_was, const View& a_now, float a_seconds)
	{
		if (std::hypot(a_now.at.x - a_was.at.x, a_now.at.y - a_was.at.y, a_now.at.z - a_was.at.z) > JUMP) {
			return a_now;
		}
		const float share = Share(a_seconds);
		const auto  mix = [&](float a_a, float a_b) { return a_a + (a_b - a_a) * share; };
		return { { a_now.at.x, a_now.at.y, mix(a_was.at.z, a_now.at.z) },
			TurnTo(a_was.heading, a_now.heading, share), mix(a_was.pitch, a_now.pitch) };
	}
}

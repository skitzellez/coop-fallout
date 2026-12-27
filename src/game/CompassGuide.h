#pragma once

#include "game/HeightArrow.h"

#include <cmath>
#include <cstdint>
#include <string>

// What a friend's mark on the compass says beside where it is, free of the game so it is unit tested: how far they are, and
// whether the mark stands for them or for the door between us (they are in a building and we are not, or the other way
// round), which used to take the mark off the compass altogether.
namespace CompassGuide
{
	enum class Where : std::uint8_t
	{
		kHere,     // the mark is them
		kInside,   // the mark is the door to them, who are in an interior
		kOutside,  // the mark is our way out, and they are outside
	};

	// Metres as the label tells them: every metre near, every five farther off, so a mark in the distance isn't rewritten at
	// each step.
	inline int Metres(float a_units)
	{
		const float metres = a_units * HeightArrow::UNITS_TO_METERS;
		if (!(metres > 0.0f)) {
			return 0;
		}
		return metres < 100.0f ? static_cast<int>(std::lround(metres)) : static_cast<int>(std::lround(metres / 5.0f)) * 5;
	}

	// How bright a downed friend's mark is at a_seconds: between DIMMEST and 1, PULSES times a second.
	inline constexpr double DIMMEST = 0.45;
	inline constexpr double PULSES = 1.4;

	inline double Pulse(double a_seconds)
	{
		return DIMMEST + (1.0 - DIMMEST) * (0.5 + 0.5 * std::cos(a_seconds * PULSES * 6.283185307179586));
	}

	inline const char* TextKey(Where a_where, bool a_down)
	{
		if (a_down) {
			return "compass.friend_down";
		}
		return a_where == Where::kInside ? "compass.friend_inside" : a_where == Where::kOutside ? "compass.friend_outside" : "compass.friend";
	}
}

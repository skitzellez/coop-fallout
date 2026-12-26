#pragma once

#include "game/MenuIconPlace.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

// The health bar over a friend's stand-in: how high it hangs, how it is drawn and in what color. Kept free of the game
// so it can be tested; UiHealthHud finds the friends, ui/HealthHud draws the bars.
namespace HealthBarRules
{
	// How a friend's bar reads.
	enum class Look : std::uint8_t
	{
		kFine,  // over half
		kHurt,  // half or less
		kLow,   // a quarter or less
		kDown,  // knocked down, waiting for help
		kDead,
	};

	[[nodiscard]] constexpr Look LookOf(std::uint8_t a_percent, bool a_downed)
	{
		if (a_downed) {
			return Look::kDown;
		}
		if (a_percent == 0) {
			return Look::kDead;
		}
		return a_percent > 50 ? Look::kFine : a_percent > 25 ? Look::kHurt : Look::kLow;
	}

	// The seconds a friend who went down a_since ago can still be helped, of a_whole; none below 0.
	[[nodiscard]] constexpr int SecondsLeft(float a_since, float a_whole)
	{
		const float left = a_whole - a_since;
		return left > 0.0f ? static_cast<int>(left + 0.999f) : 0;
	}

	// How full a downed friend's bar is: the time left, in percent.
	[[nodiscard]] constexpr std::uint8_t TimeLeft(float a_since, float a_whole)
	{
		if (!(a_whole > 0.0f)) {
			return 0;
		}
		return static_cast<std::uint8_t>(std::clamp((a_whole - a_since) / a_whole, 0.0f, 1.0f) * 100.0f);
	}

	// Over the head node, and the most and least that may be above the feet: a node the animation throws about (a
	// ragdoll, a stand-in half built) doesn't take the bar with it.
	inline constexpr float OVER_HEAD = 26.0f;
	inline constexpr float LEAST = 45.0f;
	inline constexpr float MOST = 210.0f;

	[[nodiscard]] inline float HeightOf(float a_headAboveFeet)
	{
		return std::isfinite(a_headAboveFeet) ? std::clamp(a_headAboveFeet + OVER_HEAD, LEAST, MOST) : MenuIconPlace::OVER_FEET;
	}

	// The height follows the head (a crouch, power armor) over about this long, so a walk's bob doesn't shake the bar.
	inline constexpr float SETTLE_SECONDS = 0.25f;

	[[nodiscard]] inline float Settle(float a_was, float a_now, float a_seconds)
	{
		if (!(a_seconds > 0.0f)) {
			return a_was;
		}
		return a_was + (a_now - a_was) * (1.0f - std::exp(-a_seconds / SETTLE_SECONDS));
	}

	// Where the bar goes: as the menu icon's, with nothing for a friend out of view (the compass has those).
	[[nodiscard]] inline MenuIconPlace::Spot Place(const MenuIconPlace::Screen& a_screen, float a_distance, const MenuIconPlace::Stage& a_stage)
	{
		return MenuIconPlace::Place(a_screen, a_distance, a_stage);
	}
}

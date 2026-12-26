#pragma once

#include <algorithm>
#include <chrono>
#include <cstdint>

// Finds a mirrored NPC that shakes on the spot: one whose drawn place goes back on itself, or that is told to start and stop
// walking, many times in a short while without getting anywhere (an NPC in Diamond City, a live session, 2026-12-25; a friend's
// stand-in that had just arrived where another stood, 2026-12-26: its owner is nudged to and fro, and our copy obeys every
// nudge). Such a one is held still (Hold) until its owner really walks. Fed once a frame; kept free of the game (tests/ShakeWatchTests.cpp).
class ShakeWatch
{
public:
	using Clock = std::chrono::steady_clock;

	static constexpr auto          WINDOW = std::chrono::seconds(2);
	static constexpr auto          SAID_AGAIN = std::chrono::seconds(20);
	static constexpr std::uint32_t TURNS = 10;      // back on itself, in a window
	static constexpr std::uint32_t FLIPS = 6;       // walking to standing or back, in a window
	static constexpr float         STEP = 0.3f;     // units: a smaller move is no move
	static constexpr float         WARP = 60.0f;    // units in a frame: placed, not moved
	static constexpr float         NOWHERE = 40.0f; // units from the window's start to its end: a walker gets further

	static constexpr auto          CALM = std::chrono::seconds(3);      // held still at first; twice as long each time it shakes again
	static constexpr auto          CALM_MOST = std::chrono::seconds(24);
	static constexpr auto          REALLY = std::chrono::milliseconds(300);  // its owner on the move this long without a stop: it walks
	static constexpr float         WALKS = 25.0f;   // units a second (MoveSync::START)
	static constexpr float         ON_SPOT = 15.0f; // units from where the window began, at most: held still
	static constexpr float         LEASH = 12.0f;   // units: held no further from its owner's place than this

	struct Seen
	{
		std::uint32_t turns = 0;
		std::uint32_t flips = 0;
	};

	// True when a window that ends now shook, and it is time to say so; a_seen is what was counted.
	bool Frame(float a_x, float a_y, bool a_moving, Clock::time_point a_now, Seen& a_seen)
	{
		if (start == Clock::time_point{} || a_now - last > std::chrono::seconds(1)) {
			Begin(a_x, a_y, a_now);
			x = a_x, y = a_y, moving = a_moving, last = a_now, dx = dy = 0.0f;
			return false;
		}
		last = a_now;
		const float sx = a_x - x, sy = a_y - y, length = sx * sx + sy * sy;
		if (length > WARP * WARP) {
			dx = dy = 0.0f;
			x = a_x, y = a_y;
		} else if (length > STEP * STEP) {
			count.turns += sx * dx + sy * dy < 0.0f ? 1 : 0;
			dx = sx, dy = sy;
			x = a_x, y = a_y;
		}
		const float fx = a_x - startX, fy = a_y - startY;
		reach = (std::max)(reach, fx * fx + fy * fy);
		count.flips += a_moving != moving ? 1 : 0;
		moving = a_moving;
		if (a_now - start < WINDOW) {
			return false;
		}
		const float gx = a_x - startX, gy = a_y - startY;
		const bool  shook = gx * gx + gy * gy < NOWHERE * NOWHERE && (count.turns >= TURNS || count.flips >= FLIPS);
		const bool  onSpot = reach < ON_SPOT * ON_SPOT;  // one that steps from side to side in a fight goes further
		a_seen = count;
		Begin(a_x, a_y, a_now);
		if (shook && onSpot) {
			calmFor = calmed != Clock::time_point{} && a_now - calmed < 3 * CALM_MOST ? (std::min)(calmFor * 2, std::chrono::duration_cast<Clock::duration>(CALM_MOST)) : CALM;
			calmed = a_now + calmFor;
		}
		if (!shook || (said != Clock::time_point{} && a_now - said < SAID_AGAIN)) {
			return false;
		}
		said = a_now;
		return true;
	}

	// Whether it is to be held still now; a_speed: its owner's copy's. Asked once a frame, after Frame.
	[[nodiscard]] bool Hold(float a_speed, Clock::time_point a_now)
	{
		if (!(a_speed > WALKS)) {
			walks = {};
		} else if (walks == Clock::time_point{}) {
			walks = a_now;
		}
		if (a_now >= calmed) {
			return false;
		}
		if (walks != Clock::time_point{} && a_now - walks >= REALLY) {
			calmed = a_now;
			return false;
		}
		return true;
	}

private:
	void Begin(float a_x, float a_y, Clock::time_point a_now)
	{
		start = a_now, startX = a_x, startY = a_y, count = {}, reach = 0.0f;
	}

	Clock::time_point start{};
	Clock::time_point last{};
	Clock::time_point said{};
	Clock::time_point calmed{};  // held still until then
	Clock::time_point walks{};   // its owner on the move since
	Clock::duration   calmFor = CALM;
	Seen              count;
	float             reach = 0.0f;  // the furthest from its start in this window, squared
	float             startX = 0.0f, startY = 0.0f, x = 0.0f, y = 0.0f, dx = 0.0f, dy = 0.0f;
	bool              moving = false;
};

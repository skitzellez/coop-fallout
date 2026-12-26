#include "Test.h"

#include "game/FramePace.h"

TEST("frame pace: the fastest rate the screen can show evenly that is no faster than asked")
{
	CHECK(FramePace::Interval(75, 144, 3) == 2);   // 72
	CHECK(FramePace::Interval(60, 144, 3) == 3);   // 48
	CHECK(FramePace::Interval(60, 120, 2) == 2);   // 60
	CHECK(FramePace::Interval(120, 120, 2) == 1);  // 120
	CHECK(FramePace::Interval(75, 60, 1) == 1);    // 60
	CHECK(FramePace::Interval(75, 64, 2) == 1);    // 64
	CHECK(FramePace::Interval(40, 120, 2) == 3);   // 40
}

TEST("frame pace: never faster than the game's clock keeps up with, and the engine's own when there is nothing to go by")
{
	CHECK(FramePace::Interval(1000, 144, 3) == 2);
	CHECK(FramePace::Interval(1000, 240, 4) == 2);
	CHECK(FramePace::Interval(0, 144, 3) == 3);
	CHECK(FramePace::Interval(75, 0, 3) == 3);
	CHECK(FramePace::Interval(75, 144, 0) == 0);  // vsync off by the player's settings: theirs
	CHECK(FramePace::Interval(30, 279, 5) == 5);
}

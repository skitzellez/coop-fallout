#include "Test.h"

#include "game/ShakeWatch.h"

using namespace std::chrono_literals;

namespace
{
	// Runs a_place(frame) at 50 frames a second and counts what is said.
	template <class Place>
	int Said(int a_frames, Place&& a_place)
	{
		ShakeWatch       watch;
		ShakeWatch::Seen seen;
		auto             now = ShakeWatch::Clock::time_point{ 100s };
		int              said = 0;
		for (int i = 0; i < a_frames; ++i, now += 20ms) {
			const auto [x, moving] = a_place(i);
			said += watch.Frame(x, 0.0f, moving, now, seen) ? 1 : 0;
		}
		return said;
	}
}

TEST("shake watch: one going back and forth on the spot is said once, and again only a while later")
{
	const auto shakes = [](int i) { return std::pair{ i % 2 ? 2.0f : 0.0f, true }; };
	CHECK(Said(300, shakes) == 1);
	CHECK(Said(1300, shakes) == 2);
}

TEST("shake watch: one told to walk and stand over and over is said; walking, standing, idling and being placed aren't")
{
	CHECK(Said(300, [](int i) { return std::pair{ 0.0f, i % 10 < 5 }; }) == 1);
	CHECK(Said(1000, [](int i) { return std::pair{ i * 1.5f, true }; }) == 0);
	CHECK(Said(1000, [](int) { return std::pair{ 0.0f, false }; }) == 0);
	CHECK(Said(1000, [](int i) { return std::pair{ i % 2 ? 0.1f : 0.0f, false }; }) == 0);
	CHECK(Said(1000, [](int i) { return std::pair{ i % 2 ? 500.0f : 0.0f, false }; }) == 0);
	CHECK(Said(1000, [](int i) { return std::pair{ (i / 100) % 2 ? 100.0f - i % 100 : static_cast<float>(i % 100), true }; }) == 0);
}

namespace
{
	// How many of a_frames frames after the first two seconds of shaking it is held still, its owner at a_speed(frame).
	template <class Place, class Speed>
	int Held(int a_frames, Place&& a_place, Speed&& a_speed)
	{
		ShakeWatch       watch;
		ShakeWatch::Seen seen;
		auto             now = ShakeWatch::Clock::time_point{ 100s };
		int              held = 0;
		for (int i = 0; i < a_frames; ++i, now += 20ms) {
			watch.Frame(a_place(i), 0.0f, a_speed(i) > ShakeWatch::WALKS, now, seen);
			held += watch.Hold(a_speed(i), now) ? 1 : 0;
		}
		return held;
	}
}

TEST("shake watch: one that shakes is held still, longer each time, and let go as soon as its owner really walks")
{
	const auto nudged = [](int i) { return i % 2 ? 2.0f : 0.0f; };
	const auto twitch = [](int i) { return i % 6 < 3 ? 40.0f : 0.0f; };
	CHECK(Held(99, nudged, twitch) == 0);                        // not before it is seen to shake
	CHECK(Held(1000, nudged, twitch) > 700);                     // then most of the time
	const auto walks = [&](int i) { return i < 120 ? twitch(i) : 150.0f; };
	CHECK(Held(1000, [&](int i) { return i < 120 ? nudged(i) : (i - 120) * 3.0f; }, walks) < 40);
	// Side to side in a fight, 30 units and more each way: never.
	CHECK(Held(1000, [](int i) { return i % 20 < 10 ? (i % 20) * 4.0f : 80.0f - (i % 20) * 4.0f; }, [](int i) { return i % 10 ? 200.0f : 0.0f; }) == 0);
	CHECK(Held(1000, [](int) { return 0.0f; }, [](int) { return 0.0f; }) == 0);
}

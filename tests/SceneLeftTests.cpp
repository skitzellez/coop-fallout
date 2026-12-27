#include "Test.h"
#include "game/SceneLeft.h"

using namespace std::chrono_literals;

using SceneLeft::Whose;

namespace
{
	constexpr std::uint32_t OFFICE = 0x065F63, STURGES = 0x01A4D8;
	const auto              T0 = SceneLeft::Clock::time_point{} + 1h;
}

TEST("scene left: a friend's stage's scene with nobody of it by our player is stopped, a few times at most")
{
	SceneLeft::Watch watch;
	CHECK(!watch.Update({ .scene = OFFICE, .whose = Whose::kSession }, T0));
	CHECK(!watch.Update({ .scene = OFFICE, .whose = Whose::kSession }, T0 + 9s));
	CHECK(watch.Update({ .scene = OFFICE, .whose = Whose::kSession }, T0 + 10s));
	CHECK(!watch.Update({ .scene = OFFICE, .whose = Whose::kSession }, T0 + 12s));
	CHECK(watch.Update({ .scene = OFFICE, .whose = Whose::kSession }, T0 + 15s));
	CHECK(watch.Update({ .scene = OFFICE, .whose = Whose::kSession }, T0 + 20s));
	CHECK(!watch.Update({ .scene = OFFICE, .whose = Whose::kSession }, T0 + 60s));
	CHECK(!watch.Update({}, T0 + 61s));
	CHECK(watch.TakeAgain(true, T0 + 61s) == 0);
}

TEST("scene left: one whose people are by our player, or whose menu is open, goes on")
{
	SceneLeft::Watch watch;
	CHECK(!watch.Update({ .scene = OFFICE, .whose = Whose::kSession, .people = true }, T0));
	CHECK(!watch.Update({ .scene = OFFICE, .whose = Whose::kSession, .people = true }, T0 + 60s));
	CHECK(!watch.Update({ .scene = OFFICE, .whose = Whose::kSession }, T0 + 69s));   // they walked off a moment ago
	CHECK(!watch.Update({ .scene = OFFICE, .whose = Whose::kSession, .menu = true }, T0 + 75s));
	CHECK(!watch.Update({ .scene = OFFICE, .whose = Whose::kSession, .paused = true }, T0 + 95s));
	CHECK(!watch.Update({ .scene = OFFICE, .whose = Whose::kSession }, T0 + 104s));
	CHECK(watch.Update({ .scene = OFFICE, .whose = Whose::kSession }, T0 + 105s));
}

TEST("scene left: an E on somebody else that nothing comes of ends it, and is played again once")
{
	SceneLeft::Watch watch;
	watch.Pressed(STURGES, T0);  // in no such scene: not ours to look at
	CHECK(!watch.Update({ .scene = OFFICE, .whose = Whose::kSession, .people = true }, T0 + 1s));
	watch.Pressed(STURGES, T0 + 2s);
	CHECK(!watch.Update({ .scene = OFFICE, .whose = Whose::kSession, .people = true }, T0 + 2500ms));
	CHECK(watch.Update({ .scene = OFFICE, .whose = Whose::kSession, .people = true }, T0 + 2800ms));
	CHECK(watch.TakeAgain(false, T0 + 2900ms) == 0);
	CHECK(!watch.Update({}, T0 + 3s));
	CHECK(watch.TakeAgain(true, T0 + 3s) == STURGES);
	CHECK(watch.TakeAgain(true, T0 + 3s) == 0);

	// Answered by a talk: its menu, or a scene of their own.
	watch.Update({ .scene = OFFICE, .whose = Whose::kSession, .people = true }, T0 + 10s);
	watch.Pressed(STURGES, T0 + 11s);
	CHECK(!watch.Update({}, T0 + 11100ms));
	CHECK(!watch.Update({ .scene = OFFICE, .whose = Whose::kSession, .people = true }, T0 + 14s));

	// Not freed in time: let go.
	watch.Pressed(STURGES, T0 + 20s);
	CHECK(watch.Update({ .scene = OFFICE, .whose = Whose::kSession, .people = true }, T0 + 21s));
	CHECK(watch.TakeAgain(true, T0 + 25s) == 0);
}

TEST("scene left: one that may be our player's own goes only with nobody of it near, later or for an E")
{
	SceneLeft::Watch watch;
	CHECK(!watch.Update({ .scene = OFFICE, .whose = Whose::kFriends }, T0));
	CHECK(!watch.Update({ .scene = OFFICE, .whose = Whose::kFriends }, T0 + 29s));
	CHECK(watch.Update({ .scene = OFFICE, .whose = Whose::kFriends }, T0 + 30s));

	SceneLeft::Watch ours;
	CHECK(!ours.Update({ .scene = OFFICE }, T0));
	CHECK(!ours.Update({ .scene = OFFICE }, T0 + 600s));
	ours.Pressed(STURGES, T0 + 601s);
	CHECK(!ours.Update({ .scene = OFFICE, .people = true }, T0 + 602s));
	CHECK(ours.Update({ .scene = OFFICE }, T0 + 603s));
	CHECK(ours.TakeAgain(true, T0 + 604s) == STURGES);
}

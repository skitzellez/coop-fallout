// What the log says of a trouble by itself, and which pictures stay (TroubleRules.h).

#include "Test.h"

#include "game/TroubleRules.h"

using namespace TroubleRules;
using namespace std::chrono_literals;

TEST("trouble: an NPC that walks on one spot is told once, one that gets on or works at a spot never")
{
	Walkers    walkers;
	const auto t0 = Clock::time_point{} + 1h;
	int        stuck = 0, walking = 0, seated = 0, standing = 0;
	for (int s = 0; s < 36; ++s) {
		const auto at = t0 + std::chrono::seconds{ s };
		stuck += walkers.Look({ 1, 100.0f + (s % 2) * 30.0f, 50, 0, 80 }, at);
		walking += walkers.Look({ 2, 80.0f * s, 0, 0, 80 }, at);
		seated += walkers.Look({ 3, 5, 5, 0, 80, true }, at);
		standing += walkers.Look({ 4, 9, 9, 0, 0 }, at);
	}
	CHECK(stuck == 1);
	CHECK(walking == 0);
	CHECK(seated == 0);
	CHECK(standing == 0);
	CHECK(walkers.Look({ 1, 100, 50, 0, 80 }, t0 + 40s));  // still there: tried again
	CHECK(walkers.Size() == 4);
	walkers.Tidy(t0 + 1h);
	CHECK(walkers.Size() == 0);
}

TEST("trouble: a frame that stood still in play is told, not a loading screen or a menu, and not every one")
{
	Stutters   stutters;
	const auto t0 = Clock::time_point{} + 1h;
	CHECK(!stutters.Frame(t0, true));
	CHECK(!stutters.Frame(t0 + 16ms, true));
	CHECK(stutters.Frame(t0 + 2016ms, true) == 2000ms);
	CHECK(!stutters.Frame(t0 + 5s, true));    // said just now
	CHECK(!stutters.Frame(t0 + 60s, false));  // a menu came up
	CHECK(!stutters.Frame(t0 + 90s, true));   // and went
	CHECK(stutters.Frame(t0 + 95s, true) == 5000ms);
}

TEST("trouble: the newest pictures stay, and no other file is touched")
{
	std::vector<std::string> names{ "F4Multiplayer.log", "F4Multiplayer-report-2026-12-27_10-00-00.txt", "F4Multiplayer-mark-notes.txt" };
	for (int i = 10; i < 10 + static_cast<int>(KEEP_PICTURES) + 2; ++i) {
		names.push_back("F4Multiplayer-mark-2026-12-27_10-00-" + std::to_string(i) + ".jpg");
	}
	const auto gone = PicturesToRemove(names);
	REQUIRE(gone.size() == 2);
	CHECK(gone[0] == "F4Multiplayer-mark-2026-12-27_10-00-11.jpg");
	CHECK(gone[1] == "F4Multiplayer-mark-2026-12-27_10-00-10.jpg");
	CHECK(PicturesToRemove({}).empty());
}

TEST("trouble: a settlement's numbers are said once whole, then only what changed, and a quick there and back is not")
{
	Settlements settlements;
	const auto  t0 = Clock::time_point{} + 1h;
	CHECK(settlements.Look(0x250FE, { 10, 5, 6, 12, 0, 2, 5 }, t0) == "power 10, power used 5, food 6, water 12, defense 0, beds 2, people 5");
	CHECK(settlements.Look(0x250FE, { 10, 5, 6, 12, 0, 2, 5 }, t0 + 10s).empty());
	CHECK(settlements.Look(0x250FE, { 0, 5, 6, 0, 0, 2, 5 }, t0 + 20s) == "power 10 -> 0, water 12 -> 0");
	CHECK(settlements.Look(0x250FE, { 10, 5, 6, 12, 0, 2, 5 }, t0 + 22s).empty());  // said just now
	CHECK(settlements.Look(0x250FE, { 0, 5, 6, 0, 0, 2, 5 }, t0 + 30s).empty());    // and back by then
	CHECK(settlements.Look(0x250FE, { 0, 5, 6, 12, 0, 2, 5 }, t0 + 40s) == "water 0 -> 12");
}

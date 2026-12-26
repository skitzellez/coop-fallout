#include "Test.h"

#include "game/LineSounds.h"
#include "game/LineTwins.h"

using namespace std::chrono_literals;

TEST("line twins: a friend's report of a line our copy just said is the same line; another speaker's, another line or an old one isn't")
{
	auto      now = LineTwins::Clock::time_point{ 100s };
	LineTwins own;
	CHECK(!own.Heard(1, "Another settlement needs your help.", now));
	own.Said(1, "Another settlement needs your help.", now);
	own.Said(1, "", now);
	CHECK(own.Heard(1, "Another settlement needs your help.", now + 5s));
	CHECK(!own.Heard(2, "Another settlement needs your help.", now + 5s));
	CHECK(!own.Heard(1, "I'll mark it on your map.", now + 5s));
	CHECK(!own.Heard(1, "Another settlement needs your help.", now + LineTwins::KEEP + 1s));
	for (std::uint32_t i = 0; i < 200; ++i) {
		own.Said(i, "Hey.", now + 20s);
	}
	CHECK(own.Heard(199, "Hey.", now + 21s));
	CHECK(!own.Heard(0, "Hey.", now + 21s));
}

TEST("line twins: the friend's sound of a line our copy begins is ended, and only that one")
{
	LineSounds<int> sounds;
	const auto      now = LineSounds<int>::Clock::time_point{ 100s };
	int             ended = 0;
	const auto      end = [&](auto& a_entry, auto a_why) { ended += a_entry.handle; CHECK(a_why == LineSounds<int>::Why::kTwin); };
	sounds.Start(7, 70, now, 3.0, end);
	sounds.Start(8, 80, now, 3.0, end);
	CHECK(!sounds.EndTwin(9, end));
	CHECK(sounds.EndTwin(7, end));
	CHECK(!sounds.EndTwin(7, end));
	CHECK(ended == 70);
	CHECK(sounds.Kept() == 1);
}

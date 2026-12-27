// When the power armor HUD's compass shows nothing any more (src/game/Compass.h, Compass::Stopped): its updates stop when
// the player gets out of the armor, and the count of markers it showed must not keep the HUD busy every frame.

#include "Test.h"

#include "game/Compass.h"
#include "game/CompassGuide.h"

#include <algorithm>
#include <cmath>

TEST("compass: the power armor HUD whose updates stopped while the HUD's go on shows nothing, after a few frames; a missed frame is not a stop")
{
	Compass::Stopped stopped;
	std::uint32_t    hud = 0, armor = 0;
	// In power armor: both update every frame.
	for (int i = 0; i < 20; ++i) {
		CHECK(!stopped.Frame(++hud, ++armor));
	}
	// The armor HUD missed one frame (its update ran just after ours): not a stop.
	CHECK(!stopped.Frame(++hud, armor));
	CHECK(!stopped.Frame(++hud, ++armor));
	// A menu or a loading screen stops both: not a stop either.
	for (int i = 0; i < 10; ++i) {
		CHECK(!stopped.Frame(hud, armor));
	}
	// Out of the armor: the HUD goes on, the armor HUD doesn't.
	for (std::uint32_t i = 1; i < Compass::Stopped::FRAMES; ++i) {
		CHECK(!stopped.Frame(++hud, armor));
	}
	CHECK(stopped.Frame(++hud, armor));
	CHECK(stopped.Frame(++hud, armor));
	// Back in: it updates again.
	CHECK(!stopped.Frame(++hud, ++armor));
}

TEST("compass: a friend's distance is told by the metre near and by five metres far off")
{
	const auto units = [](float a_metres) { return a_metres / HeightArrow::UNITS_TO_METERS; };
	CHECK(CompassGuide::Metres(0.0f) == 0);
	CHECK(CompassGuide::Metres(std::nanf("")) == 0);
	CHECK(CompassGuide::Metres(units(7.2f)) == 7);
	CHECK(CompassGuide::Metres(units(98.6f)) == 99);
	CHECK(CompassGuide::Metres(units(121.0f)) == 120);
	CHECK(CompassGuide::Metres(units(1234.0f)) == 1235);
}

TEST("compass: a downed friend's mark pulses between dim and full, and never goes out")
{
	double least = 2.0, most = 0.0;
	for (int i = 0; i < 1000; ++i) {
		const double alpha = CompassGuide::Pulse(i * 0.01);
		least = (std::min)(least, alpha);
		most = (std::max)(most, alpha);
	}
	CHECK(least >= CompassGuide::DIMMEST - 0.001 && least < CompassGuide::DIMMEST + 0.01);
	CHECK(most <= 1.001 && most > 0.99);
	CHECK(std::string_view{ CompassGuide::TextKey(CompassGuide::Where::kInside, true) } == "compass.friend_down");
	CHECK(std::string_view{ CompassGuide::TextKey(CompassGuide::Where::kInside, false) } == "compass.friend_inside");
}

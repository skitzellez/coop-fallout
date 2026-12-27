#include "Test.h"

#include "game/SnowRules.h"

using namespace SnowRules;

namespace
{
	constexpr std::uint32_t CLEAR = 0x0002B52A, RAIN = 0x001CA7E4, MIST = 0x001CC186;

	struct Dice
	{
		float  value = 0.0f;
		int    rolls = 0;
		float  operator()() { ++rolls; return value; }
	};
}

TEST("snow: the weather there as we arrive is let be; one the game changes to becomes snow, held for hours, then let go")
{
	Host host;
	Dice dice{ 0.1f };
	const auto at = [&](std::uint32_t a_weather, std::uint32_t a_forced, double a_days, float a_chance = 0.3f) { return host.Decide({ a_weather, a_forced, a_days }, 0, a_chance, dice); };
	CHECK(at(CLEAR, 0, 1.0) == Action{});
	CHECK(at(CLEAR, 0, 1.1) == Action{});
	CHECK(dice.rolls == 0);
	const auto set = at(RAIN, 0, 1.2);
	CHECK((set == Action{ Step::kSet, LOOKS[0].weather }));
	CHECK((at(set.weather, set.weather, 1.21) == Action{ Step::kHold, set.weather }));
	CHECK((at(set.weather, set.weather, 1.6) == Action{ Step::kRelease, 0 }));
	// The game's next pick is let be, the one after it may be snow again.
	const auto rolls = dice.rolls;
	CHECK(at(set.weather, 0, 1.61) == Action{});
	CHECK(at(MIST, 0, 1.62) == Action{});
	CHECK(dice.rolls == rolls);
	CHECK(at(RAIN, 0, 1.8).step == Step::kSet);
}

TEST("snow: never with sSnow off, over a radiation storm, or over a weather something else forced")
{
	Dice dice{ 0.0f };
	Host off;
	CHECK(off.Decide({ CLEAR, 0, 1.0 }, 0, 0.0f, dice) == Action{});
	CHECK(off.Decide({ RAIN, 0, 1.1 }, 0, 0.0f, dice) == Action{});
	Host storm;
	CHECK(storm.Decide({ CLEAR, 0, 1.0 }, 0, 1.0f, dice) == Action{});
	CHECK(storm.Decide({ RADSTORM, 0, 1.1 }, 0, 1.0f, dice) == Action{});
	Host quest;
	CHECK(quest.Decide({ CLEAR, 0, 1.0 }, 0, 1.0f, dice) == Action{});
	CHECK(quest.Decide({ MIST, MIST, 1.1 }, 0, 1.0f, dice) == Action{});
	CHECK(dice.rolls == 0);
}

TEST("snow: a weather picked by hand is set at once and held; picking the game's own lets it go; snow a save held ends")
{
	Dice dice{ 0.99f };
	Host host;
	const auto blizzard = ChoiceOf("blizzard")->weather;
	CHECK((host.Decide({ CLEAR, 0, 1.0 }, blizzard, 0.0f, dice) == Action{ Step::kSet, blizzard }));
	CHECK((host.Decide({ blizzard, blizzard, 9.0 }, blizzard, 0.0f, dice) == Action{ Step::kHold, blizzard }));
	CHECK((host.Decide({ blizzard, blizzard, 9.1 }, RAIN, 0.0f, dice) == Action{ Step::kSet, RAIN }));
	CHECK((host.Decide({ RAIN, RAIN, 9.2 }, 0, 0.0f, dice) == Action{ Step::kRelease, 0 }));
	Host loaded;
	CHECK((loaded.Decide({ blizzard, blizzard, 5.0 }, 0, 0.3f, dice) == Action{ Step::kHold, blizzard }));
	CHECK((loaded.Decide({ blizzard, blizzard, 5.1 }, 0, 0.3f, dice) == Action{ Step::kRelease, 0 }));
	CHECK(loaded.Forget() == 0u);
}

TEST("snow: colors go grey and pale without leaving their bytes; every snow weather can be picked")
{
	CHECK(Greyer(0x00FFFFFF, 0.7f) == 0x00FFFFFFu);
	CHECK(Greyer(0x00000000, 0.7f) == 0u);
	CHECK(Toward(0x00000000, 0x00102030, 1.0f) == 0x00102030u);
	CHECK(Toward(0x00405060, 0x00102030, 0.0f) == 0x00405060u);
	CHECK((Paler(0x00000000, 1.0f, 1.0f) & 0xFF) == 205u);
	for (const auto& look : LOOKS) {
		CHECK(ChoiceOf(look.key) && ChoiceOf(look.key)->weather == look.weather);
	}
	CHECK(!ChoiceOf("lava"));
	CHECK(!ChanceOf("always"));
}

TEST("snow: roofs are looked for steeply however slanted the flakes fall; a steep fall, and none, is left as it is")
{
	const auto blizzard = CoverWay({ 0.848f, 0.0f, -0.530f });
	CHECK(std::abs(blizzard.x / -blizzard.z - COVER_SLANT) < 0.001f);
	CHECK(std::abs(std::hypot(blizzard.x, blizzard.y, blizzard.z) - 1.0f) < 0.001f);
	const auto both = CoverWay({ -0.6f, 0.6f, -0.529f });
	CHECK(both.x < 0.0f && both.y > 0.0f && both.z < -0.98f);
	CHECK(CoverWay({ 0.05f, 0.0f, -0.99f }).x == 0.05f);
	CHECK(CoverWay({ 0.0f, 0.0f, 0.0f }).z == 0.0f);  // nothing falls: the engine looks straight down by itself
	CHECK(CoverWay({ 0.0f, 0.0f, -1.0f }).z == -1.0f);
}

TEST("snow: a storm's plants sway no faster than the game's own; the wider box is filled as far as the engine draws")
{
	CHECK(Sway(200) == 60);
	CHECK(Sway(20) == 20);
	CHECK(Filled(6.0f) > 20.0f && Filled(6.0f) < 21.0f);
	CHECK(Filled(24.0f) == 40.0f);
}

TEST("snow: the box of flakes is placed where the shader wraps every flake into it, whatever the sign of the player's place")
{
	constexpr float BOX_SIZE = 1800.0f;
	const auto wrapped = [](float a_flake, float a_offset) {  // as the shader does it: the fraction, its sign kept
		const float p = (a_flake + a_offset) / BOX_SIZE;
		const float f = std::abs(p) - std::floor(std::abs(p));
		return (p < 0.0f ? -f : f) * BOX_SIZE;
	};
	CHECK(wrapped(100.0f, -900.0f) < 0.0f);  // the engine's own: a box behind
	for (const float eye : { 8651.5f, -14985.5f, 787.3f, -80965.0f, 90909.0f }) {
		for (const float middle : { -BOX_SIZE / 2, 0.0f, BOX_SIZE / 2 }) {
			const float offset = Ahead(std::fmod(500.0f - eye, BOX_SIZE), BOX_SIZE) - middle;
			for (float flake = 0.0f; flake < BOX_SIZE; flake += 90.0f) {
				CHECK(wrapped(flake, offset) >= 0.0f && wrapped(flake, offset) <= BOX_SIZE);
			}
		}
	}
}

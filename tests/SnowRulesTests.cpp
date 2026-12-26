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

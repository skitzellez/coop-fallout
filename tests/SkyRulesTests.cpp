#include "Test.h"

#include "game/SkyRules.h"
#include "game/SnowRules.h"

#include <random>
#include <set>

using namespace SkyRules;

TEST("sky: every weather is made of a record of its own, none of the snow's, and its numbers are ones the engine takes")
{
	std::set<std::uint32_t> used;
	std::set<std::string_view> keys;
	for (const auto& look : SnowRules::LOOKS) {
		used.insert(look.weather);
	}
	for (const auto& sky : SKIES) {
		CHECK(used.insert(sky.weather).second);
		CHECK(keys.insert(sky.key).second);
		CHECK(!SnowRules::Of(sky.from) && !Of(sky.from));
		CHECK(sky.fall.density <= 40.0f);
		CHECK((sky.fall.what == Falls::kNothing) == (sky.fall.density == 0.0f));
		CHECK(SnowRules::ChoiceOf(sky.key) && SnowRules::ChoiceOf(sky.key)->weather == sky.weather);
	}
}

TEST("sky: darker and lighter keep a color in its bytes")
{
	CHECK(Darker(0x00FFFFFF, 1.0f) == 0u);
	CHECK(Darker(0x00FFFFFF, -0.5f) == 0x00FFFFFFu);
	CHECK(Darker(0x00204060, 0.5f) == 0x00102030u);
}

TEST("forecast: fair weather, then a front that builds, breaks and clears; the season decides which")
{
	std::minstd_rand                      dice{ 5 };
	std::uniform_real_distribution<float> even{ 0.0f, 1.0f };
	const auto                            roll = [&] { return even(dice); };
	const auto year = [&](std::uint32_t a_month) {
		Forecast                forecast;
		std::set<std::uint32_t> seen;
		std::uint32_t           last = 0;
		int                     changes = 0;
		for (double days = 10.0; days < 310.0; days += 1.0 / 240.0) {
			const auto now = forecast.Now(days, a_month, roll);
			CHECK(now != 0);
			CHECK(forecast.Until() > days);
			changes += now != last ? 1 : 0;
			last = now;
			seen.insert(now);
		}
		CHECK(changes > 600);
		return seen;
	};
	const auto winter = year(1), summer = year(7), autumn = year(10);
	CHECK(winter.contains(detail::BLIZZARD));
	CHECK(!winter.contains(Named("heat")->weather));
	CHECK(summer.contains(Named("thunder")->weather));
	CHECK(summer.contains(Named("heat")->weather));
	CHECK(!summer.contains(detail::SNOW));
	CHECK(autumn.contains(Named("densefog")->weather));
}

TEST("forecast: a night slept through moves it on, another save starts it over, and what comes next is told")
{
	Forecast forecast;
	const auto half = [] { return 0.5f; };
	const auto first = forecast.Now(20.0, 7, half);
	const auto next = forecast.Next();
	const auto until = forecast.Until();
	CHECK(forecast.Now(until - 0.001, 7, half) == first);
	CHECK(forecast.Now(until + 0.001, 7, half) == next);
	CHECK(forecast.Now(until + 1.0, 7, half) != 0u);
	CHECK(forecast.Until() > until + 1.0);
	CHECK(forecast.Now(3.0, 7, half) != 0u);
	CHECK(forecast.Until() < 5.0);
	forecast.Forget();
	CHECK(forecast.Next() == 0u);
}

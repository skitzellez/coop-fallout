#include "Test.h"

#include "game/HealthBarRules.h"

#include <limits>

// Friends' health bars: how one reads, how high it hangs, and where it goes (src/game/HealthBarRules.h).
using namespace HealthBarRules;

TEST("health bar: green over half, amber to a quarter, red below, and down before dead")
{
	CHECK(LookOf(100, false) == Look::kFine);
	CHECK(LookOf(51, false) == Look::kFine);
	CHECK(LookOf(50, false) == Look::kHurt);
	CHECK(LookOf(26, false) == Look::kHurt);
	CHECK(LookOf(25, false) == Look::kLow);
	CHECK(LookOf(1, false) == Look::kLow);
	CHECK(LookOf(0, false) == Look::kDead);
	CHECK(LookOf(0, true) == Look::kDown);
	CHECK(LookOf(40, true) == Look::kDown);
}

TEST("health bar: it hangs over the head, and a wild head node doesn't take it away")
{
	CHECK(HeightOf(120.0f) == 120.0f + OVER_HEAD);
	CHECK(HeightOf(-500.0f) == LEAST);
	CHECK(HeightOf(9000.0f) == MOST);
	CHECK(HeightOf(std::numeric_limits<float>::quiet_NaN()) == MenuIconPlace::OVER_FEET);
}

TEST("health bar: the height settles toward the head, and no time moves nothing")
{
	CHECK(Settle(150.0f, 90.0f, 0.0f) == 150.0f);
	const float soon = Settle(150.0f, 90.0f, 0.016f);
	CHECK(soon < 150.0f && soon > 140.0f);
	CHECK(Settle(150.0f, 90.0f, 5.0f) < 90.1f);
}

TEST("health bar: shown in view and near enough, not behind or far off")
{
	CHECK(Place({ 0.5f, 0.5f, 0.9f }, 300.0f, {}).shown);
	CHECK(!Place({ 0.5f, 0.5f, 1.2f }, 300.0f, {}).shown);
	CHECK(!Place({ 1.4f, 0.5f, 0.9f }, 300.0f, {}).shown);
	CHECK(!Place({ 0.5f, 0.5f, 0.9f }, MenuIconPlace::MAX_DISTANCE + 1.0f, {}).shown);
}

TEST("health bar: a downed friend's bar runs out with the time to help them")
{
	CHECK(HealthBarRules::SecondsLeft(0.0f, 45.0f) == 45);
	CHECK(HealthBarRules::SecondsLeft(12.4f, 45.0f) == 33);
	CHECK(HealthBarRules::SecondsLeft(60.0f, 45.0f) == 0);
	CHECK(HealthBarRules::TimeLeft(0.0f, 45.0f) == 100);
	CHECK(HealthBarRules::TimeLeft(22.5f, 45.0f) == 50);
	CHECK(HealthBarRules::TimeLeft(60.0f, 45.0f) == 0);
	CHECK(HealthBarRules::TimeLeft(5.0f, 0.0f) == 0);
}

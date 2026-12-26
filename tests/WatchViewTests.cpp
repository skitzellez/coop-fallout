#include "Test.h"

#include "game/WatchView.h"

#include <cmath>

namespace
{
	bool Near(float a_a, float a_b) { return std::abs(a_a - a_b) < 0.001f; }
}

TEST("watch view: the camera looks where the friend does, by heading and by pitch")
{
	for (const float heading : { 0.0f, 1.0f, 3.0f, -2.0f, 6.0f }) {
		for (const float pitch : { 0.0f, 0.5f, -1.2f }) {
			const auto [right, look, up] = WatchView::AxesOf(heading, pitch);
			// Right, forward and up are square to each other, right-handed.
			CHECK(Near(right.x * look.x + right.y * look.y + right.z * look.z, 0.0f));
			CHECK(Near(right.y * look.z - right.z * look.y, up.x));
			CHECK(Near(right.z * look.x - right.x * look.z, up.y));
			CHECK(Near(right.x * look.y - right.y * look.x, up.z));
			CHECK(Near(look.x, std::sin(heading) * std::cos(pitch)));
			CHECK(Near(look.y, std::cos(heading) * std::cos(pitch)));
			CHECK(Near(look.z, std::sin(pitch)));
		}
	}
}

TEST("watch view: it turns the short way round, stays with a running head, glides its bob and jumps a door")
{
	const WatchView::View was{ { 0, 0, 0 }, 3.1f, 0 };
	const auto            turned = WatchView::Follow(was, { { 10, 0, 10 }, -3.1f, 0 }, 0.05f);
	CHECK(turned.heading > 3.1f);
	CHECK(turned.heading < 3.2f);
	CHECK(Near(turned.at.x, 10.0f));  // never behind a running friend
	CHECK(turned.at.z > 0.0f);
	CHECK(turned.at.z < 10.0f);
	CHECK(Near(WatchView::Follow(was, { { 5000, 0, 0 }, 1.0f, 0 }, 0.01f).at.x, 5000.0f));
	CHECK(Near(WatchView::Follow(was, { { 0, 0, 10 }, 3.1f, 0 }, 0.0f).at.z, 0.0f));
}

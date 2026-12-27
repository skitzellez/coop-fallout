// The wires a friend strung while an end waited for the host's game (WaitingWires.h): asked once both ends are the host's.

#include "Test.h"

#include "game/WaitingWires.h"

#include <map>

using namespace WaitingWires;

namespace
{
	struct World
	{
		std::map<std::uint32_t, End> ends;
		std::vector<Pair>            asked;
		bool                         room = true;

		std::size_t Look(Book& a_book)
		{
			return a_book.Look(
				[&](std::uint32_t a_id) {
					const auto it = ends.find(a_id);
					return it != ends.end() ? it->second : End::kOurs;
				},
				[&](const Pair& a_pair) {
					if (room) {
						asked.push_back(a_pair);
					}
					return room;
				});
		}
	};
}

TEST("waiting wires: one is asked once, when both its ends are the host's")
{
	Book  book;
	World world{ { { 1, End::kWaits }, { 2, End::kWaits } }, {}, true };
	CHECK(book.Add(1, 2, 9));
	CHECK(!book.Add(2, 1, 9));  // the same wire, the other way round
	CHECK(!book.Add(1, 1, 9));
	CHECK(!book.Add(0, 1, 9));
	CHECK(world.Look(book) == 0);
	world.ends[1] = End::kCopy;  // taken over one after the other
	for (std::uint32_t i = 0; i < LOST_AFTER * 3; ++i) {
		CHECK(world.Look(book) == 0);
	}
	CHECK(world.asked.empty());
	world.ends[2] = End::kCopy;
	world.room = false;  // too many requests wait already
	world.Look(book);
	CHECK(book.Size() == 1);
	world.room = true;
	world.Look(book);
	world.Look(book);
	CHECK(world.asked.size() == 1);
	CHECK(world.asked[0].from == 1 && world.asked[0].to == 2 && world.asked[0].bench == 9);
	CHECK(book.Size() == 0);
}

TEST("waiting wires: one is given up once an end is neither for long")
{
	Book  book;
	World world{ { { 1, End::kWaits }, { 2, End::kCopy } }, {}, true };
	book.Add(1, 2, 9);
	world.ends[1] = End::kOurs;  // its word came, and it is taken over at the next look
	for (std::uint32_t i = 0; i + 1 < LOST_AFTER; ++i) {
		CHECK(world.Look(book) == 0);
	}
	world.ends[1] = End::kWaits;
	world.Look(book);
	world.ends[1] = End::kOurs;  // refused: ours for good
	for (std::uint32_t i = 0; i + 1 < LOST_AFTER; ++i) {
		CHECK(world.Look(book) == 0);
	}
	CHECK(world.Look(book) == 1);
	CHECK(book.Size() == 0);
	CHECK(world.asked.empty());
}

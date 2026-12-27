// A type held twice in a reference's extra data (DoubledExtra.h): the later ones come out, and the list stays whole.

#include "Test.h"

#include "game/DoubledExtra.h"

#include <vector>

using namespace DoubledExtra;

namespace
{
	constexpr std::uint8_t WIRE = 0xB4;

	struct Built
	{
		std::vector<Node> nodes;
		List              list{};

		explicit Built(const std::vector<std::uint8_t>& a_types) :
			nodes(a_types.size())
		{
			list.tail = &list.head;
			for (std::size_t i = 0; i < a_types.size(); ++i) {
				nodes[i].type = a_types[i];
				*list.tail = &nodes[i];
				list.tail = &nodes[i].next;
			}
		}

		std::vector<std::uint8_t> Types() const
		{
			std::vector<std::uint8_t> out;
			for (auto node = list.head; node; node = node->next) {
				out.push_back(node->type);
			}
			return out;
		}
	};

	using Types = std::vector<std::uint8_t>;
}

TEST("doubled extra: the later ones of the type come out, the first and the rest stay in order")
{
	Built built{ { 0x0E, 0x50, 0xD0, WIRE, WIRE, 0x40 } };
	CHECK(Unlink(built.list, WIRE) == 1);
	CHECK((built.Types() == Types{ 0x0E, 0x50, 0xD0, WIRE, 0x40 }));
	CHECK(built.list.tail == &built.nodes[5].next);
	CHECK(Unlink(built.list, WIRE) == 0);
}

TEST("doubled extra: one at the end leaves the list's end where the next is added")
{
	Built built{ { WIRE, 0x50, WIRE, WIRE } };
	CHECK(Unlink(built.list, WIRE) == 2);
	CHECK((built.Types() == Types{ WIRE, 0x50 }));
	CHECK(built.list.tail == &built.nodes[1].next);
	Node added{};
	added.type = 0x40;
	*built.list.tail = &added;
	CHECK((built.Types() == Types{ WIRE, 0x50, 0x40 }));
}

TEST("doubled extra: an empty list, and one without the type, are left as they are")
{
	Built none{ {} };
	CHECK(Unlink(none.list, WIRE) == 0);
	CHECK(none.list.tail == &none.list.head);
	Built other{ { 0x40, 0x40 } };
	CHECK(Unlink(other.list, WIRE) == 0);
	CHECK((other.Types() == Types{ 0x40, 0x40 }));
}

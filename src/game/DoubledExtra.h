#pragma once

#include <cstddef>
#include <cstdint>

// A reference's extra data list that holds the same type twice, and the later ones taken out of it. The list (ExtraDataList
// +0x8 in 1.11.240, read from its add +2726A0, ID 2190080, and its remove +272860, ID 2190083): the first node, the address of
// the last node's next pointer, then a bit for each type present. The engine never looks for a second one: it reads the first,
// and removing the first clears the type's bit with the second still in the list. A load over the reference in memory then
// finds the type in the list (it walks it, +294760, ID 2190664), asks for it by its bit, is given none, and writes the saved
// data through that null pointer (+2B10D0): the game closes.
//
// No game code, so it can be tested (tests/DoubledExtraTests.cpp).
namespace DoubledExtra
{
	struct Node
	{
		void*         vtable;
		Node*         next;  // +0x8
		std::uint16_t flags;
		std::uint8_t  type;  // +0x12
	};
	static_assert(offsetof(Node, next) == 0x8 && offsetof(Node, type) == 0x12);

	struct List
	{
		Node*         head;
		Node**        tail;  // the last node's next, or the head of an empty list
		std::uint8_t* present;
	};

	inline constexpr std::size_t MAX_NODES = 1024;  // a list longer than that is no list

	// Every node of that type after the first taken out (the caller holds the list's lock for writing). They are let go of, not
	// freed: another thread may be reading one. How many.
	inline std::size_t Unlink(List& a_list, std::uint8_t a_type)
	{
		std::size_t out = 0;
		bool        first = true;
		Node**      link = &a_list.head;
		for (std::size_t i = 0; *link && i < MAX_NODES; ++i) {
			const auto node = *link;
			if (node->type != a_type || first) {
				first = first && node->type != a_type;
				link = &node->next;
				continue;
			}
			if (a_list.tail == &node->next) {
				a_list.tail = link;
			}
			*link = node->next;  // (its own next stays, for a reader standing on it)
			++out;
		}
		return out;
	}
}

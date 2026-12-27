#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

// The wires a friend strung at the host's settlement that the host's game can't string yet, because an end still waits for it
// (WaitingOwn.h). Each is remembered by its two ends here and asked of the host once both ends are the host's pieces. The
// ends keep their reference IDs as they are taken over, so a pair stays good. In memory only: a pair is of this world and this
// run of the game. No game code, so it can be tested (tests/WaitingWiresTests.cpp).
namespace WaitingWires
{
	enum class End : std::uint8_t
	{
		kCopy,   // the host's piece: can be wired
		kWaits,  // ours, and it waits for the host's game
		kOurs,   // neither (ours for good, gone, or just between the two)
	};

	inline constexpr std::size_t MAX = 512;
	// Looks in a row an end may be neither before the wire is given up: a piece whose word came is neither for a moment.
	// (An end that was scrapped is given up the same way.)
	inline constexpr std::uint32_t LOST_AFTER = 60;

	struct Pair
	{
		std::uint32_t from = 0;
		std::uint32_t to = 0;
		std::uint32_t bench = 0;
		std::uint32_t lost = 0;  // looks in a row an end was neither
	};

	class Book
	{
	public:
		// False: known already (either way round), no pair at all, or too many.
		bool Add(std::uint32_t a_from, std::uint32_t a_to, std::uint32_t a_bench)
		{
			if (a_from == 0 || a_to == 0 || a_from == a_to || pairs.size() >= MAX || Has(a_from, a_to)) {
				return false;
			}
			pairs.push_back({ a_from, a_to, a_bench });
			return true;
		}

		[[nodiscard]] bool Has(std::uint32_t a_from, std::uint32_t a_to) const
		{
			return std::ranges::any_of(pairs, [&](const Pair& a_pair) { return (a_pair.from == a_from && a_pair.to == a_to) || (a_pair.from == a_to && a_pair.to == a_from); });
		}

		// One look: each pair whose ends are both the host's is asked (a_ask; false: not now, kept) and taken out; one with an
		// end that is neither for long is given up. How many were given up.
		template <class EndOf, class Ask>
		std::size_t Look(EndOf&& a_endOf, Ask&& a_ask)
		{
			std::size_t lost = 0;
			std::erase_if(pairs, [&](Pair& a_pair) {
				const End from = a_endOf(a_pair.from), to = a_endOf(a_pair.to);
				if (from == End::kCopy && to == End::kCopy) {
					return static_cast<bool>(a_ask(a_pair));
				}
				if (from != End::kOurs && to != End::kOurs) {
					a_pair.lost = 0;
					return false;
				}
				if (++a_pair.lost < LOST_AFTER) {
					return false;
				}
				++lost;
				return true;
			});
			return lost;
		}

		[[nodiscard]] std::size_t Size() const { return pairs.size(); }
		void                      Clear() { pairs.clear(); }

	private:
		std::vector<Pair> pairs;
	};
}

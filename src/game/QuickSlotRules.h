#pragma once

#include <cstdint>
#include <optional>
#include <span>

// Which item a quick slot is to give. The game keeps a slot's item as a number: the owner and the item's place in the bag. A bag
// that changed since (an item given, taken or shared) has something else at that place until the Pip-Boy's list is made anew: a
// shotgun's slot once drew a baton (2026-12-25). The mark on the item itself is what the player set. Kept free of the game so it
// can be tested without it.
namespace QuickSlotRules
{
	struct Mark
	{
		std::uint32_t item = 0;
		bool          worn = false;
	};

	enum class Do : std::uint8_t
	{
		kGame,     // as the game does it
		kNothing,  // the game would draw something else, and the slot's own is in use already
		kEquip,    // the game would draw something else: the marked one instead
	};

	struct Answer
	{
		Do          what = Do::kGame;
		std::size_t mark = 0;
	};

	// a_meant: the item the favorites menu shows in the slot (0: none). a_draws: the one the game's number names now (0: none).
	[[nodiscard]] constexpr Answer Decide(std::uint32_t a_meant, std::uint32_t a_draws, std::span<const Mark> a_marks)
	{
		if (a_marks.empty() || a_draws == 0) {
			return {};
		}
		std::optional<std::size_t> aim;
		for (std::size_t i = 0; i < a_marks.size(); ++i) {
			if (a_marks[i].item == a_meant && (!aim || a_marks[i].worn)) {
				aim = i;
			}
		}
		if (!aim) {
			if (a_marks.size() != 1) {
				return {};  // more than one, and none is the one shown: no telling which
			}
			aim = 0;
		}
		if (a_marks[*aim].item == a_draws) {
			return {};
		}
		return { a_marks[*aim].worn ? Do::kNothing : Do::kEquip, *aim };
	}
}

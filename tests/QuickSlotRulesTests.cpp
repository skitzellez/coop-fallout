#include "Test.h"

#include "game/QuickSlotRules.h"

#include <array>

using QuickSlotRules::Decide;
using QuickSlotRules::Do;
using QuickSlotRules::Mark;

TEST("quick slots: the item the player put in the slot is drawn, whatever has its old place in the bag")
{
	constexpr std::uint32_t SHOTGUN = 0x14831C, BATON = 0x8E736;
	const std::array        one{ Mark{ SHOTGUN } };
	CHECK(Decide(SHOTGUN, SHOTGUN, one).what == Do::kGame);
	CHECK(Decide(SHOTGUN, BATON, one).what == Do::kEquip);
	CHECK(Decide(0, BATON, one).what == Do::kEquip);
	const std::array worn{ Mark{ SHOTGUN, true } };
	CHECK(Decide(SHOTGUN, SHOTGUN, worn).what == Do::kGame);  // pressed again: the game puts it away
	CHECK(Decide(SHOTGUN, BATON, worn).what == Do::kNothing);
	const std::array both{ Mark{ BATON }, Mark{ SHOTGUN } };
	CHECK(Decide(SHOTGUN, BATON, both).what == Do::kEquip);
	CHECK(Decide(SHOTGUN, BATON, both).mark == 1u);
	CHECK(Decide(0x1234, BATON, both).what == Do::kGame);
	CHECK(Decide(SHOTGUN, BATON, {}).what == Do::kGame);
	CHECK(Decide(SHOTGUN, 0, one).what == Do::kGame);
}

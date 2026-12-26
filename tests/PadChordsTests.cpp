#include "Test.h"

#include "game/PadChords.h"

using namespace std::chrono_literals;
using PadChords::Action;
using PadChords::Chords;

namespace
{
	constexpr auto VIEW = PadChords::VIEW;

	struct Pad
	{
		Chords                      chords;
		PadChords::Clock::time_point now{ 100s };
		bool                        on = true;

		std::uint16_t Hold(std::uint16_t a_buttons, std::chrono::milliseconds a_for = 16ms)
		{
			std::uint16_t out = 0;
			const auto    end = now + a_for;
			do {
				now += 16ms;
				out = chords.Filter({ .buttons = a_buttons }, now, on).buttons;
			} while (now < end);
			return out;
		}
	};
}

TEST("pad chords: View with a direction is a co-op action, and the game sees neither")
{
	Pad pad;
	CHECK(pad.Hold(VIEW) == 0);
	CHECK(pad.Hold(VIEW | PadChords::UP) == 0);
	CHECK(pad.Hold(PadChords::UP) == 0);  // View let go first: the direction still isn't a favorite
	CHECK(pad.Hold(0) == 0);
	CHECK(pad.chords.TakeActions() == std::vector{ Action::kMenu });
	pad.Hold(VIEW);
	pad.Hold(VIEW | PadChords::LEFT, 400ms);  // held: once
	pad.Hold(VIEW);
	pad.Hold(VIEW | PadChords::RIGHT);
	CHECK(pad.Hold(0) == 0);  // and no tap of View after it
	CHECK(pad.chords.TakeActions() == (std::vector{ Action::kPing, Action::kTogether }));
}

TEST("pad chords: down tapped picks a friend, held goes to them")
{
	Pad pad;
	pad.Hold(VIEW);
	pad.Hold(VIEW | PadChords::DOWN, 200ms);
	CHECK(pad.chords.TakeActions().empty());
	pad.Hold(VIEW);
	CHECK(pad.chords.TakeActions() == std::vector{ Action::kTeleportPick });
	pad.Hold(VIEW | PadChords::DOWN, 1500ms);
	pad.Hold(0);
	CHECK(pad.chords.TakeActions() == std::vector{ Action::kTeleportGo });
}

TEST("pad chords: View alone and the favorites stay the game's")
{
	Pad pad;
	CHECK(pad.Hold(PadChords::UP | 0x1000) == (PadChords::UP | 0x1000));
	pad.Hold(0);
	CHECK(pad.Hold(VIEW, 100ms) == 0);
	CHECK(pad.Hold(0) == VIEW);  // the tap, as it is let go
	CHECK(pad.Hold(0, 200ms) == 0);
	CHECK(pad.Hold(VIEW, 800ms) == VIEW);  // held: workshop mode
	CHECK(pad.Hold(0) == 0);
	CHECK(pad.chords.TakeActions().empty());
}

TEST("pad chords: off, everything passes; a menu opening over it leaves no button held")
{
	Pad pad;
	pad.on = false;
	CHECK(pad.Hold(VIEW | PadChords::UP) == (VIEW | PadChords::UP));
	pad.on = true;
	CHECK(pad.Hold(VIEW | PadChords::UP) == (VIEW | PadChords::UP));  // held since before: the game's
	pad.Hold(0);
	pad.Hold(VIEW);
	pad.Hold(VIEW | PadChords::UP);
	pad.on = false;  // our menu is up
	CHECK(pad.Hold(VIEW | PadChords::UP) == 0);
	CHECK(pad.Hold(0) == 0);
	CHECK(pad.Hold(PadChords::UP) == PadChords::UP);  // and works the menu
	CHECK(pad.chords.TakeActions() == std::vector{ Action::kMenu });
}

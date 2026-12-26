#pragma once

#include "game/PadPlan.h"

#include <chrono>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

// The co-op actions on a controller: View (Back, Share, Create) held with a direction of the D-pad. The game's own use of
// both is kept: View tapped goes to the game as a tap when it is let go, held alone it goes to the game after PASS_AFTER
// (workshop mode), and the D-pad's favorites are the game's whenever View isn't held. Kept free of the game so it can be
// tested; VirtualPad.cpp puts it between the controller and the game.
namespace PadChords
{
	using Clock = PadPlan::Clock;

	inline constexpr std::uint16_t UP = 0x0001, DOWN = 0x0002, LEFT = 0x0004, RIGHT = 0x0008, VIEW = 0x0020;
	inline constexpr std::uint16_t DPAD = UP | DOWN | LEFT | RIGHT;

	inline constexpr auto PASS_AFTER = std::chrono::milliseconds(600);  // View alone held this long is the game's
	inline constexpr auto TAP_LASTS = std::chrono::milliseconds(80);    // a tap handed over late lasts this long
	inline constexpr auto HOLD = std::chrono::milliseconds(1000);       // View and down: to a friend at once (the teleport key's hold)

	enum class Action : std::uint8_t
	{
		kMenu,          // up: the multiplayer menu
		kPing,          // left: "over here"
		kTogether,      // right: what to do with the friend looked at (a Stimpak, a hug), or the answer to their question
		kTeleportPick,  // down, tapped: which friend
		kTeleportGo,    // down, held: to them
	};

	class Chords
	{
	public:
		// The controller's state as the game is to see it. a_on: in play in a session, with no menu open.
		[[nodiscard]] PadPlan::Gamepad Filter(PadPlan::Gamepad a_in, Clock::time_point a_now, bool a_on)
		{
			const bool          view = (a_in.buttons & VIEW) != 0;
			const std::uint16_t dpad = a_in.buttons & DPAD;
			const std::uint16_t fresh = dpad & static_cast<std::uint16_t>(~lastDpad);
			if (view && !lastView && a_on) {
				holding = true;
				used = passed = false;
				since = a_now;
				tapUntil.reset();
			}
			if (holding && view) {
				if (a_on) {
					Take(fresh, dpad, a_now);
				} else {
					used = true;  // a menu opened over it: what is still held is nobody's
					downAt.reset();
				}
				passed = passed || (!used && a_now - since >= PASS_AFTER);
				swallowed |= dpad;
			} else if (holding) {
				if (downAt && a_on) {
					Fire(Action::kTeleportPick);
				}
				downAt.reset();
				if (a_on && !used && !passed) {
					tapUntil = a_now + TAP_LASTS;
				}
				holding = false;
			}
			swallowed &= dpad;  // a direction pressed with View is none of the game's until it is let go
			lastView = view;
			lastDpad = dpad;

			a_in.buttons &= static_cast<std::uint16_t>(~swallowed);
			if (holding && (used || !passed)) {
				a_in.buttons &= static_cast<std::uint16_t>(~VIEW);
			}
			if (tapUntil && a_now < *tapUntil) {
				a_in.buttons |= VIEW;
			}
			return a_in;
		}

		[[nodiscard]] std::vector<Action> TakeActions() { return std::exchange(actions, {}); }

	private:
		void Fire(Action a_action)
		{
			if (actions.size() < 8) {
				actions.push_back(a_action);
			}
		}

		void Take(std::uint16_t a_fresh, std::uint16_t a_dpad, Clock::time_point a_now)
		{
			if (a_fresh != 0) {
				used = true;
			}
			if (a_fresh & UP) {
				Fire(Action::kMenu);
			} else if (a_fresh & LEFT) {
				Fire(Action::kPing);
			} else if (a_fresh & RIGHT) {
				Fire(Action::kTogether);
			} else if (a_fresh & DOWN) {
				downAt = a_now;
			}
			if (!downAt) {
				return;
			}
			if (a_now - *downAt >= HOLD) {
				Fire(Action::kTeleportGo);
				downAt.reset();
			} else if (!(a_dpad & DOWN)) {
				Fire(Action::kTeleportPick);
				downAt.reset();
			}
		}

		bool                             lastView = false;
		std::uint16_t                    lastDpad = 0;
		std::uint16_t                    swallowed = 0;
		bool                             holding = false;  // View went down in play and is still held
		bool                             used = false;     // with a direction: none of the game's any more
		bool                             passed = false;   // held alone long enough: the game sees it
		Clock::time_point                since{};
		std::optional<Clock::time_point> tapUntil;
		std::optional<Clock::time_point> downAt;
		std::vector<Action>              actions;
	};
}

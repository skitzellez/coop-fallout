#pragma once

#include <chrono>
#include <cstdint>
#include <utility>

// A scene a friend's stage started here with our player in it (SceneHold: the session's), left standing. A game that joins
// a story catches up on its quests' stages within seconds, and their scripts start the scenes they started for the friend:
// Nick Valentine's talk in his office (Getting a Clue, 00065F63) held a player who had just joined, in Sanctuary, waiting
// for a Nick who was nowhere near. Only a later stage of its quest would have ended it, and those had all come. The engine
// starts no talk with a player who is in a scene: for as long as it stood, no NPC answered them (Sturges, whom only the
// host could talk to; in a game, 2026-12-26).
//
// So the session's scene is stopped here once nobody of it has been by our player for LEFT, with no dialogue menu open; and
// at once when they press E on somebody who is not in it and nothing comes of it within ANSWER, whoever is near: they are
// done with it, and that E is played again. A scene whose people are by our player goes on (Codsworth's search).
//
// A quest a friend moves on is often started by another quest's stage, and its first scene has begun before a stage of its
// own came: SceneHold takes that one for our player's (the very same 00065F63, a day it was slower). So a scene of a quest
// with friends' stages in it goes too, after LEFT_FRIENDS; and one of any shared quest (a save made while they stood in
// one) when an E goes unanswered. Both only with nobody of it near: with somebody there it may be our player's own talk.
//
// Kept free of the game so it can be tested.
namespace SceneLeft
{
	using Clock = std::chrono::steady_clock;

	inline constexpr float NEAR = 4000.0f;  // somebody of the scene is by our player
	inline constexpr auto  LEFT = std::chrono::seconds(10);
	inline constexpr auto  LEFT_FRIENDS = std::chrono::seconds(30);
	inline constexpr auto  ANSWER = std::chrono::milliseconds(800);
	inline constexpr auto  RETRY = std::chrono::seconds(5);
	inline constexpr int   MAX_TRIES = 3;
	inline constexpr auto  AGAIN_FOR = std::chrono::seconds(3);  // the E is played again this long after the stop, or not at all

	enum class Whose : std::uint8_t
	{
		kOurs,     // a shared quest's, nothing else known
		kFriends,  // of a quest friends' stages were set on here
		kSession,  // a friend's stage started it (QuestSync::SessionScene)
	};

	struct Facts
	{
		std::uint32_t scene = 0;       // the scene our player is in, a shared quest's (0: none, or no such)
		Whose         whose = Whose::kOurs;
		bool          menu = false;    // the dialogue menu is open
		bool          people = false;  // somebody of it is loaded within NEAR of our player
		bool          paused = false;  // a loading screen, or the game stands still
	};

	class Watch
	{
	public:
		// Our player pressed E on a living NPC who is not in the scene.
		void Pressed(std::uint32_t a_npc, Clock::time_point a_now)
		{
			if (scene != 0) {
				pressed = a_npc;
				pressedAt = a_now;
			}
		}

		// Whether to stop the scene now.
		bool Update(const Facts& a_facts, Clock::time_point a_now)
		{
			if (a_facts.scene != scene) {
				scene = a_facts.scene;
				tries = 0;
				stoppedAt = {};
				since = a_now;
				pressed = 0;
			}
			if (scene == 0) {
				return false;
			}
			if (a_facts.menu || a_facts.paused) {
				since = a_now;
				pressed = 0;
				return false;
			}
			if (a_facts.people) {
				since = a_now;
			}
			const bool unanswered = pressed != 0 && a_now - pressedAt >= ANSWER && (a_facts.whose == Whose::kSession || !a_facts.people);
			const bool alone = a_facts.whose != Whose::kOurs && a_now - since >= (a_facts.whose == Whose::kSession ? LEFT : LEFT_FRIENDS);
			if ((!unanswered && !alone) || tries >= MAX_TRIES || (tries > 0 && a_now - stoppedAt < RETRY)) {
				return false;
			}
			++tries;
			stoppedAt = a_now;
			if (unanswered) {
				again = pressed;
				againAt = a_now;
				pressed = 0;
			}
			return true;
		}

		// Whom to press E on again, once the player is in no scene and no menu: said once (0: nobody).
		std::uint32_t TakeAgain(bool a_free, Clock::time_point a_now)
		{
			if (again == 0) {
				return 0;
			}
			if (a_now - againAt >= AGAIN_FOR) {
				again = 0;
				return 0;
			}
			return a_free ? std::exchange(again, 0) : 0;
		}

		[[nodiscard]] int Tries() const { return tries; }

	private:
		std::uint32_t     scene = 0;
		std::uint32_t     pressed = 0;
		std::uint32_t     again = 0;
		int               tries = 0;
		Clock::time_point since{};
		Clock::time_point pressedAt{};
		Clock::time_point stoppedAt{};
		Clock::time_point againAt{};
	};
}

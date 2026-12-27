// The silver dog of a player whose friend has Dogmeat (game/SecondDogRules.h): which dogs wear the coat, over which materials,
// and when the dog that was asked for comes.

#include "Test.h"

#include "game/SecondDogRules.h"

using namespace std::chrono_literals;
using SecondDogRules::Gift;

TEST("second dog: a dog of Dogmeat's record made at run time wears the coat, Dogmeat and other dogs don't")
{
	CHECK(SecondDogRules::Is(0xFF00100B, SecondDogRules::DOGMEAT_BASE));
	CHECK(!SecondDogRules::Is(SecondDogRules::DOGMEAT, SecondDogRules::DOGMEAT_BASE));
	CHECK(!SecondDogRules::Is(0xFF00100B, 0x0B2BF1));
}

TEST("second dog: the coat goes over his fur by the material's name as a model has it, and never over his eyes")
{
	CHECK(SecondDogRules::Wears("Materials\\actors\\Dogmeat\\DogmeatBody.BGSM"));
	CHECK(SecondDogRules::Wears("data\\materials\\Actors/dogmeat/dogmeatheadfur.bgsm"));
	CHECK(!SecondDogRules::Wears("Materials\\actors\\Dogmeat\\DogmeatEyes.BGSM"));
	CHECK(!SecondDogRules::Wears("Materials\\actors\\COOP\\SilverBody.BGSM"));
	CHECK(!SecondDogRules::Wears(""));
}

TEST("second dog: it comes once the slots have been free for a moment, one dog for one asking")
{
	Gift       gift;
	const auto t = Gift::Clock::time_point{} + 1h;
	CHECK(!gift.Due(t, true));  // nobody asked
	gift.Ask(t);
	gift.Ask(t + 1s);
	CHECK(gift.Asked());
	CHECK(!gift.Due(t, false));  // Dogmeat is still in the slot
	CHECK(!gift.Due(t + 5s, true));
	CHECK(!gift.Due(t + 6s, false));  // taken again: the moment starts over
	CHECK(!gift.Due(t + 7s, true));
	CHECK(!gift.Due(t + 8s, true));
	CHECK(gift.Due(t + 9s, true));
	CHECK(!gift.Asked());
	CHECK(!gift.Due(t + 20s, true));
}

TEST("second dog: an asking that can't be met for a minute, or a load, ends it")
{
	Gift       gift;
	const auto t = Gift::Clock::time_point{} + 1h;
	gift.Ask(t);
	CHECK(!gift.Due(t + 61s, true));
	CHECK(!gift.Asked());
	gift.Ask(t + 70s);
	gift.Drop();
	CHECK(!gift.Due(t + 80s, true));
}

TEST("second dog: the talk is with the dog looked at, else the one that walks with our player")
{
	constexpr std::uint32_t OURS = 0xFF00100B;
	CHECK(SecondDogRules::TalksTo(OURS, 0, SecondDogRules::DOGMEAT) == OURS);
	CHECK(SecondDogRules::TalksTo(SecondDogRules::DOGMEAT, OURS, OURS) == SecondDogRules::DOGMEAT);
	CHECK(SecondDogRules::TalksTo(0, OURS, SecondDogRules::DOGMEAT) == OURS);
	CHECK(SecondDogRules::TalksTo(0, 0, OURS) == OURS);
}

TEST("second dog: asked along, it takes the place the game gave Dogmeat, unless he is a friend's")
{
	CHECK(SecondDogRules::WrongDog(SecondDogRules::DOGMEAT, true, false));
	CHECK(!SecondDogRules::WrongDog(SecondDogRules::DOGMEAT, true, true));
	CHECK(!SecondDogRules::WrongDog(SecondDogRules::DOGMEAT, false, false));
	CHECK(!SecondDogRules::WrongDog(0xFF00100B, true, false));
}

TEST("second dog: a friend's dog is no companion of ours, whatever the record the two share says")
{
	constexpr std::uint32_t OURS = 0xFF00100B, COPY = 0xFF00136C;
	using SecondDogRules::DOGMEAT;
	using SecondDogRules::WithUs;
	CHECK(WithUs(DOGMEAT, false, DOGMEAT));   // the host's own, with their friend's copy by them
	CHECK(!WithUs(COPY, false, DOGMEAT));
	CHECK(!WithUs(COPY, false, 0));
	CHECK(WithUs(OURS, false, OURS));         // the friend's game
	CHECK(!WithUs(DOGMEAT, true, OURS));
	CHECK(!WithUs(DOGMEAT, false, OURS));     // gone home from his owner
	CHECK(WithUs(DOGMEAT, false, 0));         // nothing read yet: the game's word
}

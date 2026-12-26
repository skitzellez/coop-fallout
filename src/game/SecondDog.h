#pragma once

#include <string>

// The silver dog of a player whose friend has Dogmeat (SecondDogRules.h). Main thread.
namespace SecondDog
{
	// Our recruit of Dogmeat was refused: a dog of our own comes, once he has gone back to his owner.
	void Ask();
	[[nodiscard]] bool Asked();

	// Whether the dog our player last talked to, or would now, is their own second dog (DogmeatQuest's alias holds it).
	[[nodiscard]] bool Chosen();

	// Every frame, in a session or not: the coat on each second dog in sight, and the dog that was asked for. a_free: the
	// companions' slots are empty (Companions).
	void Frame();

	// A load: what was asked before it is off.
	void OnGameLoaded();

	[[nodiscard]] std::string Describe();
}

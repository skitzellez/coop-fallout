// Copyright (c) 2026 Skitzelles - part of COOP Fallout, a fork of F4Multiplayer (github.com/Jolley71717/F4Multiplayer).
// GPL-3.0-or-later with the Modding and Linking exceptions; see LICENSE and EXCEPTIONS.

#pragma once

#include "Protocol.h"

// The session's gameplay settings are the host's: difficulty, the share of kill XP and whether a
// lethal hit knocks a player down. The host's game reports them (and again whenever the host
// changes one); every other game plays by them, whatever its own settings say. Main thread only.
namespace Rules
{
	// Host: reports its settings. Everyone else: keeps the game on the host's difficulty.
	// Call every frame. a_inSession: welcomed by a server.
	void Frame(bool a_inSession);

	[[nodiscard]] std::vector<std::vector<std::uint8_t>> TakeOutgoing();

	// The host's settings arrived.
	void Apply(const Protocol::Rules& a_rules);

	// Left the session: back to our own settings.
	void Reset();

	// Share of a friend's kill XP we get (the host's figure while in a session).
	[[nodiscard]] float XpShare();

	// Whether a lethal hit knocks us down instead of killing us (the host's choice while in a session).
	[[nodiscard]] bool Revive();

	// Sets this game's difficulty (0 very easy .. 4 very hard). False if it could not be set.
	bool SetDifficulty(std::uint8_t a_level);

	[[nodiscard]] std::string Describe();
}

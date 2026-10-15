// Copyright (c) 2026 Skitzelles - part of COOP Fallout, a fork of F4Multiplayer (github.com/Jolley71717/F4Multiplayer).
// GPL-3.0-or-later with the Modding and Linking exceptions; see LICENSE and EXCEPTIONS.

#pragma once

// A character that left Vault 111 without playing the opening through (pulled out by console, or a
// start that went wrong) has no Pip-Boy and keeps the opening's locked controls: the weapon can't
// be drawn and the Pip-Boy doesn't open. In co-op that leaves one player unable to fight. Once a
// player is out in the world this puts both right. Main thread only.
namespace Kit
{
	// Checks now and then and repairs when needed. Call every frame.
	void Frame();

	// Repairs now, whether or not it looks needed. Returns what was done.
	std::string Repair();

	// For tests: locks fighting and menus the way a skipped opening leaves them.
	std::string LockForTest();

	// The Pip-Boy count and every set of locked controls, for diagnosis.
	[[nodiscard]] std::string Describe();
}

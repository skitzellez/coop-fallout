// Copyright (c) 2026 Skitzelles - part of COOP Fallout, a fork of F4Multiplayer (github.com/Jolley71717/F4Multiplayer).
// GPL-3.0-or-later with the Modding and Linking exceptions; see LICENSE and EXCEPTIONS.

#pragma once

// Several players on one PC: every player runs their own copy of the game (the launcher sets
// F4MP_PLAYER=1, 2, ...) and the copies talk to each other over the normal session, on 127.0.0.1.
// This part keeps the copies apart: separate settings/log/dev-channel files, and input that only
// reaches the copy it belongs to (keyboard and mouse for one player, a controller for the other).
namespace LocalCoop
{
	// Which local player this copy of the game is (1, 2, ...). 0 = an ordinary single game.
	int Player();

	// "" for an ordinary game, "_p2" for player 2: appended to per-copy file names.
	std::string Suffix();

	// "P2" for player 2: the folder, under the plugin's own, its files are kept in ("" for an ordinary game).
	std::string Folder();

	// An environment variable set by the launcher ("" when it is not set).
	[[nodiscard]] std::string Env(const char* a_name);

	// Installs the controller routing. Call once, after the settings are loaded.
	void Install();

	// Points this copy at its own save folder. Call when the game's settings have been read.
	void UseOwnSaveFolder();

	// How many times the game has asked for the controller so far: it does every frame, so a number
	// that stops growing means the game is stuck. Safe from any thread.
	[[nodiscard]] std::uint64_t Heartbeat();

	// Dev channel: "pad <lx> <ly> <rx> <ry> <lt> <rt> <buttons hex> [ms]" holds a made-up controller
	// state for a while (sticks -1..1, triggers 0..1), "pad off" stops it, "pad" reports the state.
	std::string PadCommand(std::string_view a_args);
}

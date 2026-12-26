#pragma once

#include <string>

// The bleed-out camera in a friend's eyes while our player waits on the ground for their help (WatchView.h).
namespace WatchFriend
{
	// Every frame, on the main thread: whether our player watches now.
	void Frame(bool a_watch);
	// For the dev channel.
	[[nodiscard]] std::string Describe();
}

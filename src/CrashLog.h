#pragma once

#include <string>

// Why did the game go away? Writes F4Multiplayer<suffix>_crash.log next to the plugin log when
// the game hits a fatal exception or asks to exit, with the code, the module and offset and
// the call stack. Without it a closed game leaves nothing behind (no Windows error report).
namespace CrashLog
{
	void Install(const std::string& a_suffix);

	// A line of our own in the same file ("what were we doing"), e.g. before a risky step.
	void Note(const char* a_text);
}

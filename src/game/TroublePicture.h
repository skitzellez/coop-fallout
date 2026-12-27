#pragma once

#include <filesystem>
#include <string>

// A picture of the game's own window, never of anything else on the screen, as a small .jpg. Any thread but the window's own.
namespace TroublePicture
{
	inline constexpr int MAX_WIDTH = 1600;

	// Empty: saved. Else why not.
	[[nodiscard]] std::string Save(const std::filesystem::path& a_file);
}

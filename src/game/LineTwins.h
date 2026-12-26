#pragma once

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <deque>
#include <string>
#include <string_view>

// One line, heard once. A scene can run in two games at once: each has its own copy of the speaker say the line, and each tells
// the other. The friend's was left out only while our copy was talking already as it came, so one that came a moment before our
// copy began, or just after it was done, was heard twice (a live session, 2026-12-25). So the lines our own copies say are kept
// for a while: a friend's twin of one isn't said, and one being said as our copy begins the same line is ended
// (Conversations::Watch, Apply). By our copy's id and the text. Kept free of the game so it is tested (tests/LineTwinsTests.cpp).
class LineTwins
{
public:
	using Clock = std::chrono::steady_clock;

	static constexpr auto        KEEP = std::chrono::seconds(12);
	static constexpr std::size_t MOST = 64;

	// Our copy of this speaker began a line.
	void Said(std::uint32_t a_actor, std::string_view a_text, Clock::time_point a_now)
	{
		Drop(a_now);
		if (a_text.empty()) {
			return;
		}
		if (lines.size() >= MOST) {
			lines.pop_front();
		}
		lines.push_back({ a_actor, std::string{ a_text }, a_now });
	}

	// Whether our copy said this line a moment ago: a friend's report of it is the same line again.
	[[nodiscard]] bool Heard(std::uint32_t a_actor, std::string_view a_text, Clock::time_point a_now)
	{
		Drop(a_now);
		return std::ranges::any_of(lines, [&](const Line& a_line) { return a_line.actor == a_actor && a_line.text == a_text; });
	}

	void Clear() { lines.clear(); }

private:
	struct Line
	{
		std::uint32_t     actor = 0;
		std::string       text;
		Clock::time_point at{};
	};

	void Drop(Clock::time_point a_now)
	{
		while (!lines.empty() && a_now - lines.front().at > KEEP) {
			lines.pop_front();
		}
	}

	std::deque<Line> lines;
};

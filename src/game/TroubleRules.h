#pragma once

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <format>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

// Troubles the game can see for itself, written to the log as "Trouble:" lines so a problem nobody reported at the time can be
// found afterwards, and which marks' pictures stay. No game code, so it can be tested (tests/TroubleRulesTests.cpp);
// TroubleMark.h asks it.
namespace TroubleRules
{
	using Clock = std::chrono::steady_clock;

	// ---- An NPC that walks and gets nowhere ----

	inline constexpr float WALKS = 20.0f;             // units a second its legs walk at, at least
	inline constexpr float GETS_NOWHERE = 40.0f;      // units it is from where it was seen first, at most: against a wall it slides and is put back
	inline constexpr auto  NOWHERE_FOR = std::chrono::seconds{ 8 };
	inline constexpr auto  TRY_AGAIN = std::chrono::seconds{ 30 };  // the same NPC, still there
	inline constexpr auto  SAY_AGAIN = std::chrono::minutes{ 5 };   // its details in the log

	struct Step
	{
		std::uint32_t id = 0;
		float         x = 0, y = 0, z = 0;
		float         speed = 0;
		bool          seated = false;  // in a seat, at a work spot, or getting in or out: its motion may be a stale one
	};

	class Walkers
	{
	public:
		// True once an NPC has walked on one spot for NOWHERE_FOR (again only after TRY_AGAIN).
		[[nodiscard]] bool Look(const Step& a_step, Clock::time_point a_now)
		{
			auto&      one = seen[a_step.id];
			const auto dx = a_step.x - one.x, dy = a_step.y - one.y, dz = a_step.z - one.z;
			one.lookedAt = a_now;
			if (!one.since || a_step.seated || a_step.speed < WALKS || dx * dx + dy * dy + dz * dz > GETS_NOWHERE * GETS_NOWHERE) {
				one.x = a_step.x, one.y = a_step.y, one.z = a_step.z;
				one.since = a_now;
				return false;
			}
			if (a_now - *one.since < NOWHERE_FOR || (one.said && a_now - *one.said < TRY_AGAIN)) {
				return false;
			}
			one.said = a_now;
			return true;
		}

		// Those not looked at for a while go.
		void Tidy(Clock::time_point a_now)
		{
			std::erase_if(seen, [&](const auto& a_entry) { return a_now - a_entry.second.lookedAt > SAY_AGAIN; });
		}

		void Clear() { seen.clear(); }
		[[nodiscard]] std::size_t Size() const { return seen.size(); }

	private:
		struct One
		{
			float                            x = 0, y = 0, z = 0;
			std::optional<Clock::time_point> since, said;
			Clock::time_point                lookedAt{};
		};
		std::unordered_map<std::uint32_t, One> seen;
	};

	// ---- A game that stands still ----

	inline constexpr auto STUTTER = std::chrono::milliseconds{ 1500 };   // a frame this long in play is worth a line
	inline constexpr auto STUTTER_AGAIN = std::chrono::seconds{ 30 };

	class Stutters
	{
	public:
		// The length of the frame that just ended, when it is worth a line. a_play: in the world, with no menu or loading screen.
		[[nodiscard]] std::optional<std::chrono::milliseconds> Frame(Clock::time_point a_now, bool a_play)
		{
			const auto before = std::exchange(last, a_now);
			const bool played = std::exchange(play, a_play);
			if (!before || !played || !a_play) {
				return std::nullopt;
			}
			const auto took = std::chrono::duration_cast<std::chrono::milliseconds>(a_now - *before);
			if (took < STUTTER || (said && a_now - *said < STUTTER_AGAIN)) {
				return std::nullopt;
			}
			said = a_now;
			return took;
		}

	private:
		std::optional<Clock::time_point> last, said;
		bool                             play = false;
	};

	// ---- A settlement's numbers ----

	inline constexpr std::array<std::string_view, 7> FIGURES{ "power", "power used", "food", "water", "defense", "beds", "people" };
	inline constexpr auto                            FIGURES_AGAIN = std::chrono::seconds{ 5 };  // of the same settlement

	// What changed in each settlement's numbers since they were last said, so a log shows when power or water was lost.
	class Settlements
	{
	public:
		using Values = std::array<std::uint32_t, FIGURES.size()>;

		// Empty: nothing new, or said a moment ago (it is then said later, against what was said last).
		[[nodiscard]] std::string Look(std::uint32_t a_bench, const Values& a_values, Clock::time_point a_now)
		{
			const auto [it, fresh] = said.try_emplace(a_bench, One{ a_values, a_now });
			auto& one = it->second;
			std::string out;
			if (!fresh && (one.values == a_values || a_now - one.at < FIGURES_AGAIN)) {
				return out;
			}
			for (std::size_t i = 0; i < FIGURES.size(); ++i) {
				if (fresh || one.values[i] != a_values[i]) {
					out += out.empty() ? "" : ", ";
					out += fresh ? std::format("{} {}", FIGURES[i], a_values[i]) : std::format("{} {} -> {}", FIGURES[i], one.values[i], a_values[i]);
				}
			}
			one = { a_values, a_now };
			return out;
		}

		void Clear() { said.clear(); }

	private:
		struct One
		{
			Values            values{};
			Clock::time_point at{};
		};
		std::unordered_map<std::uint32_t, One> said;
	};

	// ---- The marks' pictures ----

	inline constexpr std::string_view PICTURE_PREFIX = "F4Multiplayer-mark-";
	inline constexpr std::string_view PICTURE_SUFFIX = ".jpg";
	inline constexpr std::size_t      KEEP_PICTURES = 20;

	// Of the files in the log's folder, the marks' pictures that go: the newest KEEP_PICTURES stay (their names are their times).
	[[nodiscard]] inline std::vector<std::string> PicturesToRemove(std::vector<std::string> a_names)
	{
		std::erase_if(a_names, [](const std::string& a_name) { return !a_name.starts_with(PICTURE_PREFIX) || !a_name.ends_with(PICTURE_SUFFIX); });
		std::ranges::sort(a_names, std::greater{});
		a_names.erase(a_names.begin(), a_names.begin() + static_cast<std::ptrdiff_t>((std::min)(a_names.size(), KEEP_PICTURES)));
		return a_names;
	}
}

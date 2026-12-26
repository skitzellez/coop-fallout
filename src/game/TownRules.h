#pragma once

#include <array>
#include <chrono>
#include <cstdint>
#include <optional>
#include <string_view>

// Where a downed player who gives up wakes up: a town (Downed.cpp moves them, Party::BringToTown does the travel). Kept free of
// the game so it is tested (tests/TownRulesTests.cpp). A town is one the player's map has; Sanctuary, everybody's first, always is.
namespace TownRules
{
	using Clock = std::chrono::steady_clock;

	struct Point
	{
		float x = 0.0f;
		float y = 0.0f;
		float z = 0.0f;
	};

	inline constexpr std::uint32_t COMMONWEALTH = 0x00003C;
	inline constexpr std::uint32_t DIAMOND_CITY = 0x000F94;  // its own worldspace, counted from another corner than the Commonwealth
	inline constexpr std::uint32_t GOODNEIGHBOR = 0x054BD5;  // its own worldspace, counted as the Commonwealth is

	struct Town
	{
		std::string_view key;         // what sGiveUpTown calls it
		const char*      title;
		std::uint32_t    marker;      // its map marker (Fallout4.esm)
		std::uint32_t    worldspace;
		Point            landing;     // where the game's own fast travel puts the player: the marker's linked reference
		Point            onMap;       // where it is in the Commonwealth, to tell the nearest
	};

	inline constexpr std::array<Town, 4> TOWNS{ {
		{ "sanctuary", "Sanctuary", 0x072A48, COMMONWEALTH, { -78807.0f, 89795.0f, 7847.0f }, { -78807.0f, 89795.0f } },
		{ "diamondcity", "Diamond City", 0x01CAD5, DIAMOND_CITY, { -940.0f, -1942.0f, -978.0f }, { -13664.0f, -29759.0f } },
		{ "goodneighbor", "Goodneighbor", 0x022628, GOODNEIGHBOR, { 20528.0f, -11923.0f, 612.0f }, { 20528.0f, -11923.0f } },
		{ "bunkerhill", "Bunker Hill", 0x02B880, COMMONWEALTH, { 18196.0f, 12610.0f, 1108.0f }, { 18196.0f, 12610.0f } },
	} };

	inline constexpr std::string_view NEAREST = "nearest";
	inline constexpr std::string_view OFF = "off";  // giving up watches the friend at once, as before there were towns

	constexpr bool Known(std::string_view a_choice)
	{
		if (a_choice == NEAREST || a_choice == OFF) {
			return true;
		}
		for (const auto& town : TOWNS) {
			if (town.key == a_choice) {
				return true;
			}
		}
		return false;
	}

	// Where a player in the open is in the Commonwealth's own count; nothing for a place that isn't part of it (an interior too).
	constexpr std::optional<Point> OnMap(std::uint32_t a_worldspace, const Point& a_at)
	{
		if (a_worldspace == COMMONWEALTH || a_worldspace == GOODNEIGHBOR) {
			return a_at;
		}
		if (a_worldspace == DIAMOND_CITY) {
			return TOWNS[1].onMap;
		}
		return std::nullopt;
	}

	// The town to wake up in. a_from: the last place known in the open; a_found(town): the player's map has it. A town asked for
	// by name that isn't found yet is the nearest found instead. Nothing: turned off.
	template <class Found>
	constexpr const Town* Pick(std::string_view a_choice, const std::optional<Point>& a_from, Found a_found)
	{
		if (a_choice == OFF) {
			return nullptr;
		}
		const Town* best = nullptr;
		double      closest = 0.0;
		for (std::size_t i = 0; i < TOWNS.size(); ++i) {
			const auto& town = TOWNS[i];
			if (i != 0 && !a_found(town)) {
				continue;
			}
			if (town.key == a_choice) {
				return &town;
			}
			const double x = a_from ? static_cast<double>(town.onMap.x) - a_from->x : 0.0;
			const double y = a_from ? static_cast<double>(town.onMap.y) - a_from->y : 0.0;
			const double away = x * x + y * y;
			if (!best || away < closest) {
				best = &town;
				closest = away;
			}
		}
		return best;
	}

	// The way there: got up first (a player moved while down keeps the down's camera), then the travel. Knocked down again before
	// it (enemies stand around), they get up again; the trip is over once they stand in the town.
	class Trip
	{
	public:
		enum class Step
		{
			kNone,
			kGetUp,   // down: up again without help
			kGo,      // up: start the travel (said again every RETRY until Going)
			kThere,   // arrived
			kStuck,   // no way found in GIVE_UP: they stay where they are
		};

		struct Facts
		{
			bool down = false;       // waiting for help
			bool up = false;         // up, the get-up over (or in a fight, where nobody waits for it)
			bool travelling = false; // the travel is on its way (Party::Arriving)
			bool paused = false;
		};

		static constexpr auto RETRY = std::chrono::seconds(1);
		static constexpr auto LIMIT = std::chrono::seconds(60);

		void Begin(const Town& a_town, Clock::time_point a_now)
		{
			town = &a_town;
			since = a_now;
			asked.reset();
			going = false;
		}
		void                      Cancel() { town = nullptr; }
		[[nodiscard]] const Town* To() const { return town; }
		// The travel asked for began (or was done at once, a hop within what is loaded).
		void Went() { going = true; }

		Step Update(const Facts& a_facts, Clock::time_point a_now)
		{
			if (!town || a_facts.paused) {
				return Step::kNone;
			}
			if (a_facts.down) {
				going = false;
				return Step::kGetUp;
			}
			if (going) {
				if (a_facts.travelling) {
					return Step::kNone;
				}
				town = nullptr;
				return Step::kThere;
			}
			if (a_now - since >= LIMIT) {
				town = nullptr;
				return Step::kStuck;
			}
			if (!a_facts.up || (asked && a_now - *asked < RETRY)) {
				return Step::kNone;
			}
			asked = a_now;
			return Step::kGo;
		}

	private:
		const Town*                      town = nullptr;
		Clock::time_point                since{};
		std::optional<Clock::time_point> asked;
		bool                             going = false;
	};
}

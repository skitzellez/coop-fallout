#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

// The rest of the real world's weather, beside the snow (SnowRules.h) and made the same way: weathers of Fallout4.esm that
// nothing in the game uses, dressed in memory as the game's data is ready. Each takes the sky of one of the game's own and says
// what is different. And the forecast (sWeather = real): fair days, then a front that builds up, breaks and clears, by the
// season of the game's calendar. Kept free of the game (tests/SkyRulesTests.cpp); src/game/Snow.cpp does it.
namespace SkyRules
{
	enum class Falls : std::uint8_t
	{
		kNothing,
		kRain,   // the engine's drops
		kFlakes, // our snowflakes
		kAsh,    // the same, grey
	};

	inline constexpr std::uint32_t CLEAR = 0x0002B52A, CLEAREST = 0x001D670E, OVERCAST = 0x001C8556, FOGGY = 0x001C3473, MISTY = 0x001CC186, RAINY = 0x001CA7E4,
								   DRIZZLY = 0x001CD096, RADSTORM = 0x001C3D5E, DUSTY = 0x001F61A1;
	inline constexpr std::uint32_t WIND_CLEAR = 0x0022C1C9, WIND_DARK = 0x0022C1CA, WIND_DUST = 0x0022C1CB, WIND_RAIN = 0x0022C1CD, WIND_DRIZZLE = 0x0022C1CE;
	inline constexpr std::uint32_t RAIN_LIGHT = 0x001EB8BE, RAIN_MEDIUM = 0x0003D09E, RAIN_HEAVY = 0x0003D09D, THUNDER = 0x0003FBF7;
	inline constexpr std::uint32_t DUST_AROUND = 0x001EB2D6, MIST_AROUND = 0x0002AE7A;  // what drifts past the camera

	// What a sky shows beside its clouds: a model of our own (SkyShow.h).
	enum class Shows : std::uint8_t
	{
		kNone,
		kAurora,  // by night only, as the engine does it
		kRainbow,
		kHalo,
		kTornado,
	};

	[[nodiscard]] constexpr std::string_view ModelOf(Shows a_show)
	{
		return a_show == Shows::kAurora  ? "Sky\\COOPAurora.nif" :
		       a_show == Shows::kRainbow ? "Sky\\COOPRainbow.nif" :
		       a_show == Shows::kHalo    ? "Sky\\COOPHalo.nif" :
		       a_show == Shows::kTornado ? "Sky\\COOPTornado.nif" :
		                                   "";
	}

	// By the name of the model's root.
	[[nodiscard]] constexpr Shows ShowNamed(std::string_view a_root)
	{
		return a_root == "COOPAurora"  ? Shows::kAurora :
		       a_root == "COOPRainbow" ? Shows::kRainbow :
		       a_root == "COOPHalo"    ? Shows::kHalo :
		       a_root == "COOPTornado" ? Shows::kTornado :
		                                 Shows::kNone;
	}

	struct Fall
	{
		Falls what = Falls::kNothing;
		float speed = 0.0f;    // units a second (the engine's rain: 750)
		float size = 1.0f;     // times the drop's own, or the flake's size
		float density = 0.0f;  // boxes of 1000 drawn, 40 at most (the engine's rain: 7)
		bool  dry = false;     // wets nothing
		float tall = 1.0f;     // its height by its width: a flake that falls fast is drawn long, and hail is round
	};

	struct Fog
	{
		float nearest = 0.0f;
		float day = 0.0f;  // 0: as the sky it takes
		float night = 0.0f;
		float power = 0.0f;
	};

	struct Tone
	{
		std::uint32_t tint = 0;     // 0x00BBGGRR
		float         fog = 0.0f;   // how far the fog goes to it
		float         sky = 0.0f;   // how far the sky and clouds go to the fog
		float         grey = 0.0f;  // how much of its color everything loses
		float         dark = 0.0f;  // how much of its light
		bool          dusk = false; // the tint at sunset and sunrise only
	};

	struct Sky
	{
		std::string_view key;
		std::uint32_t    weather;  // the unused weather it is made of
		std::uint32_t    from;     // the game's weather whose sky it takes
		Fall             fall;
		std::uint8_t     wind;
		std::uint8_t     turbulence;
		Fog              fog;
		Tone             tone;
		std::uint32_t    windSound;
		std::uint32_t    fallSound = 0;
		std::uint8_t     thunder = 0;  // 0 none; a strike every (this x 30 ms) or so: smaller is more often
		std::uint32_t    around = MIST_AROUND;
		std::uint8_t     comes = 100;  // of 255 parts of a game hour, how long it takes to come
		Shows            show = Shows::kNone;
	};

	inline constexpr std::array SKIES{
		// Dry skies
		Sky{ "partly", 0x0023AB9C, OVERCAST, {}, 110, 48, { 2500.0f, 250000.0f, 250000.0f, 0.34f }, { 0x00E8DCD2, 0.15f, 0.0f, 0.0f, -0.12f }, WIND_CLEAR },
		Sky{ "haze", 0x001EB2FF, CLEAR, {}, 40, 20, { 400.0f, 60000.0f, 50000.0f, 0.24f }, { 0x00BED2DC, 0.35f, 0.35f, 0.15f, 0.0f }, WIND_CLEAR },
		Sky{ "groundfog", 0x002486A5, MISTY, {}, 15, 10, { 0.0f, 9000.0f, 7000.0f, 0.30f }, { 0x00DCD7CD, 0.35f, 0.30f, 0.30f, 0.0f }, WIND_CLEAR },
		Sky{ "densefog", 0x002486A4, FOGGY, {}, 8, 6, { -100.0f, 2600.0f, 2200.0f, 0.45f }, { 0x00D7D7D2, 0.55f, 0.90f, 0.60f, 0.05f }, WIND_DARK },
		Sky{ "smoke", 0x00226448, OVERCAST, {}, 35, 30, { 0.0f, 13000.0f, 11000.0f, 0.38f }, { 0x006E8291, 0.65f, 0.70f, 0.45f, 0.22f }, WIND_DUST },
		Sky{ "heat", 0x002385FD, CLEAREST, {}, 12, 10, { 900.0f, 90000.0f, 120000.0f, 0.28f }, { 0x00AFD7F0, 0.45f, 0.18f, 0.0f, -0.12f }, WIND_CLEAR },
		Sky{ "cold", 0x002392A6, CLEAREST, {}, 90, 40, { 3000.0f, 250000.0f, 250000.0f, 0.36f }, { 0x00F5DCC3, 0.40f, 0.15f, 0.30f, 0.0f }, WIND_CLEAR, 0, 0, MIST_AROUND, 100, Shows::kHalo },
		Sky{ "redsky", 0x00216A98, CLEAR, {}, 60, 30, { 900.0f, 120000.0f, 200000.0f, 0.28f }, { 0x00285AF0, 0.65f, 0.45f, 0.0f, 0.0f, true }, WIND_CLEAR },
		Sky{ "windy", 0x001F2529, OVERCAST, {}, 235, 190, { 1600.0f, 200000.0f, 200000.0f, 0.30f }, { 0x00C8C3BE, 0.10f, 0.0f, 0.20f, 0.05f }, WIND_DUST },
		Sky{ "aurora", 0x000016EC, CLEAREST, {}, 25, 20, { 3000.0f, 250000.0f, 250000.0f, 0.36f }, { 0x00DCD2C8, 0.15f, 0.0f, 0.10f, 0.0f }, WIND_CLEAR, 0, 0, MIST_AROUND, 100, Shows::kAurora },
		Sky{ "rainbow", 0x0007548F, CLEAR, {}, 45, 30, { 1500.0f, 160000.0f, 160000.0f, 0.28f }, { 0x00E1DCD2, 0.15f, 0.05f, 0.05f, 0.05f }, WIND_CLEAR, 0, 0, MIST_AROUND, 100, Shows::kRainbow },
		// Rain
		Sky{ "drizzle", 0x002115D7, DRIZZLY, { Falls::kRain, 560.0f, 0.70f, 3.0f }, 30, 20, {}, { 0, 0.0f, 0.0f, 0.25f, 0.0f }, WIND_DRIZZLE, RAIN_LIGHT },
		Sky{ "showers", 0x0021A563, CLEAR, { Falls::kRain, 760.0f, 0.90f, 6.0f }, 85, 50, { 1200.0f, 120000.0f, 120000.0f, 0.26f }, { 0x00E1DCD2, 0.15f, 0.10f, 0.10f, 0.08f }, WIND_DRIZZLE, RAIN_LIGHT, 0, MIST_AROUND, 60 },
		Sky{ "downpour", 0x0022239A, RAINY, { Falls::kRain, 980.0f, 1.25f, 22.0f }, 120, 70, { 100.0f, 9000.0f, 8000.0f, 0.36f }, { 0x00786E69, 0.45f, 0.55f, 0.50f, 0.18f }, WIND_RAIN, RAIN_HEAVY },
		Sky{ "thunder", 0x001E5E60, RAINY, { Falls::kRain, 900.0f, 1.10f, 15.0f }, 170, 120, { 300.0f, 24000.0f, 20000.0f, 0.30f }, { 0x00645A50, 0.50f, 0.50f, 0.45f, 0.30f }, WIND_RAIN, RAIN_HEAVY, 200 },
		Sky{ "hurricane", 0x001A6994, RAINY, { Falls::kRain, 900.0f, 1.20f, 30.0f }, 255, 230, { -50.0f, 4500.0f, 4000.0f, 0.42f }, { 0x00736964, 0.65f, 0.90f, 0.60f, 0.30f }, WIND_RAIN, RAIN_HEAVY, 0, MIST_AROUND, 180 },
		Sky{ "tornado", 0x001256FB, RAINY, {}, 255, 210, { 700.0f, 90000.0f, 60000.0f, 0.30f }, { 0x00587862, 0.45f, 0.40f, 0.30f, 0.25f }, WIND_RAIN, 0, 190, MIST_AROUND, 100, Shows::kTornado },
		Sky{ "drystorm", 0x002385FB, OVERCAST, {}, 150, 110, { 900.0f, 60000.0f, 40000.0f, 0.30f }, { 0x005F5A5A, 0.40f, 0.40f, 0.35f, 0.30f }, WIND_DARK, 0, 150 },
		// Ice
		Sky{ "icerain", 0x001209AF, RAINY, { Falls::kRain, 640.0f, 0.75f, 9.0f }, 60, 30, { 200.0f, 16000.0f, 14000.0f, 0.34f }, { 0x00D2C8BE, 0.45f, 0.50f, 0.65f, 0.05f }, WIND_RAIN, RAIN_MEDIUM },
		Sky{ "sleet", 0x000A1588, OVERCAST, { Falls::kFlakes, 420.0f, 0.60f, 16.0f }, 90, 70, { 100.0f, 14000.0f, 12000.0f, 0.40f }, { 0x00CDC8C3, 0.45f, 0.60f, 0.65f, 0.08f }, WIND_RAIN, RAIN_LIGHT },
		Sky{ "hail", 0x00222394, RAINY, { Falls::kFlakes, 390.0f, 1.25f, 34.0f, true, 0.40f }, 95, 60, { 200.0f, 18000.0f, 16000.0f, 0.34f }, { 0x00647369, 0.50f, 0.55f, 0.35f, 0.25f }, WIND_RAIN, RAIN_HEAVY, 230 },
		Sky{ "thundersnow", 0x002392A3, OVERCAST, { Falls::kFlakes, 130.0f, 1.50f, 20.0f, true }, 90, 90, { -50.0f, 7000.0f, 6000.0f, 0.50f }, { 0x00C8BEB9, 0.60f, 0.85f, 0.70f, 0.15f }, WIND_DARK, 0, 250 },
		Sky{ "blowing", 0x002392A4, CLEAREST, { Falls::kFlakes, 270.0f, 0.75f, 14.0f, true }, 215, 160, { 0.0f, 12000.0f, 10000.0f, 0.40f }, { 0x00EBE1D7, 0.60f, 0.25f, 0.45f, 0.0f }, WIND_DUST },
		// Dust and ash
		Sky{ "dust", 0x00225922, DUSTY, {}, 200, 180, { 0.0f, 7000.0f, 6000.0f, 0.40f }, { 0x005F96C8, 0.65f, 0.70f, 0.0f, 0.10f }, WIND_DUST, 0, 0, DUST_AROUND },
		Sky{ "sandwall", 0x0010E3D4, DUSTY, {}, 255, 230, { -100.0f, 1700.0f, 1500.0f, 0.50f }, { 0x00467DAF, 0.85f, 0.97f, 0.0f, 0.28f }, WIND_DUST, 0, 0, DUST_AROUND, 30 },
		Sky{ "ash", 0x0021A564, OVERCAST, { Falls::kAsh, 60.0f, 2.10f, 24.0f, true }, 18, 25, { 0.0f, 15000.0f, 12000.0f, 0.42f }, { 0x006E7378, 0.60f, 0.70f, 0.70f, 0.35f }, WIND_DUST },
		Sky{ "radsnow", 0x00211221, OVERCAST, { Falls::kFlakes, 80.0f, 1.40f, 12.0f, true }, 35, 40, { 0.0f, 11000.0f, 9000.0f, 0.48f }, { 0x0078C8AA, 0.55f, 0.70f, 0.40f, 0.12f }, WIND_DARK },
	};

	[[nodiscard]] constexpr const Sky* Of(std::uint32_t a_weather)
	{
		for (const auto& sky : SKIES) {
			if (sky.weather == a_weather) {
				return &sky;
			}
		}
		return nullptr;
	}

	[[nodiscard]] constexpr const Sky* Named(std::string_view a_key)
	{
		for (const auto& sky : SKIES) {
			if (sky.key == a_key) {
				return &sky;
			}
		}
		return nullptr;
	}

	// One color (0x00BBGGRR) with a_part of its light taken, or added when under 0.
	[[nodiscard]] constexpr std::uint32_t Darker(std::uint32_t a_color, float a_part)
	{
		const auto of = [&](int a_shift) {
			return static_cast<std::uint32_t>(std::clamp(static_cast<float>((a_color >> a_shift) & 0xFF) * (1.0f - a_part) + 0.5f, 0.0f, 255.0f)) << a_shift;
		};
		return of(0) | of(8) | of(16) | (a_color & 0xFF000000u);
	}

	enum class Season : std::uint8_t
	{
		kWinter,
		kSpring,
		kSummer,
		kAutumn,
	};

	// a_month: 1 to 12, as the game's calendar counts.
	[[nodiscard]] constexpr Season SeasonOf(std::uint32_t a_month)
	{
		return a_month == 12 || a_month <= 2 ? Season::kWinter : a_month <= 5 ? Season::kSpring : a_month <= 8 ? Season::kSummer : Season::kAutumn;
	}

	namespace detail
	{
		constexpr std::uint32_t Made(std::string_view a_key) { return Named(a_key)->weather; }
		inline constexpr std::uint32_t LIGHT_SNOW = 0x002392A5, SNOW = 0x0020F46C, BLIZZARD = 0x002392A2;  // SnowRules::LOOKS
	}

	// A front: what builds up, what it brings, and what it leaves; how often it comes in each season (parts of the whole).
	struct Front
	{
		std::uint32_t                builds;
		std::uint32_t                brings;
		std::uint32_t                leaves;
		std::array<std::uint8_t, 4> often;
	};

	inline constexpr std::array FRONTS{
		Front{ OVERCAST, detail::SNOW, detail::LIGHT_SNOW, { 26, 3, 0, 4 } },
		Front{ detail::SNOW, detail::BLIZZARD, detail::Made("blowing"), { 10, 0, 0, 1 } },
		Front{ OVERCAST, detail::Made("thundersnow"), detail::SNOW, { 4, 0, 0, 0 } },
		Front{ detail::Made("icerain"), detail::Made("sleet"), OVERCAST, { 14, 3, 0, 3 } },
		Front{ detail::Made("partly"), detail::Made("cold"), detail::Made("cold"), { 18, 2, 0, 5 } },
		Front{ OVERCAST, RAINY, DRIZZLY, { 4, 18, 10, 18 } },
		Front{ detail::Made("partly"), detail::Made("showers"), detail::Made("rainbow"), { 0, 18, 14, 8 } },
		Front{ RAINY, detail::Made("downpour"), detail::Made("drizzle"), { 0, 9, 8, 9 } },
		Front{ detail::Made("windy"), detail::Made("thunder"), RAINY, { 0, 12, 18, 6 } },
		Front{ detail::Made("thunder"), detail::Made("hail"), detail::Made("partly"), { 0, 6, 5, 1 } },
		Front{ detail::Made("thunder"), detail::Made("tornado"), detail::Made("downpour"), { 0, 4, 4, 1 } },
		Front{ CLEAREST, detail::Made("aurora"), detail::Made("cold"), { 9, 3, 1, 5 } },
		Front{ detail::Made("downpour"), detail::Made("hurricane"), detail::Made("downpour"), { 0, 0, 3, 5 } },
		Front{ detail::Made("heat"), detail::Made("drystorm"), detail::Made("haze"), { 0, 2, 9, 2 } },
		Front{ detail::Made("haze"), detail::Made("heat"), detail::Made("redsky"), { 0, 2, 14, 1 } },
		Front{ detail::Made("groundfog"), detail::Made("densefog"), MISTY, { 9, 9, 3, 14 } },
		Front{ detail::Made("partly"), detail::Made("windy"), detail::Made("partly"), { 6, 9, 4, 10 } },
		Front{ DUSTY, detail::Made("dust"), detail::Made("redsky"), { 1, 3, 6, 4 } },
		Front{ detail::Made("dust"), detail::Made("sandwall"), DUSTY, { 0, 0, 2, 1 } },
		Front{ detail::Made("haze"), detail::Made("smoke"), detail::Made("ash"), { 1, 0, 2, 4 } },
		Front{ OVERCAST, RADSTORM, MISTY, { 3, 4, 2, 4 } },
		Front{ OVERCAST, detail::Made("radsnow"), detail::LIGHT_SNOW, { 4, 0, 0, 0 } },
	};

	// The forecast, in the host's game: what the sky should be now, and what comes next and when (for the radar to come).
	class Forecast
	{
	public:
		enum class Phase : std::uint8_t
		{
			kFair,
			kBuilds,
			kBrings,
			kLeaves,
		};

		// a_days: the game's days so far. a_roll(): evenly 0 to 1.
		template <class Roll>
		std::uint32_t Now(double a_days, std::uint32_t a_month, Roll&& a_roll)
		{
			constexpr double FORGET = 4.0;  // days: another save, or a long time gone
			if (weather == 0 || a_days < since - 0.01 || a_days > until + FORGET) {
				phase = Phase::kFair;
				since = a_days;
				Fair(a_days, SeasonOf(a_month), a_roll);
			}
			while (a_days >= until) {
				since = until;
				switch (phase) {
				case Phase::kFair:
					phase = Phase::kBuilds;
					weather = FRONTS[front].builds;
					until += (1.5 + 2.5 * a_roll()) / 24.0;
					break;
				case Phase::kBuilds:
					phase = Phase::kBrings;
					weather = FRONTS[front].brings;
					until += (2.0 + 4.0 * a_roll()) / 24.0;
					break;
				case Phase::kBrings:
					phase = Phase::kLeaves;
					weather = FRONTS[front].leaves;
					until += (1.5 + 2.5 * a_roll()) / 24.0;
					break;
				case Phase::kLeaves:
					phase = Phase::kFair;
					Fair(until, SeasonOf(a_month), a_roll);
					break;
				}
			}
			return weather;
		}

		[[nodiscard]] std::uint32_t Next() const
		{
			return weather == 0 ? 0 : phase == Phase::kFair ? FRONTS[front].builds : phase == Phase::kBuilds ? FRONTS[front].brings : phase == Phase::kBrings ? FRONTS[front].leaves : CLEAR;
		}
		[[nodiscard]] double Until() const { return until; }
		void                 Forget() { *this = {}; }

	private:
		// Fair weather from a_from, and the front that ends it.
		template <class Roll>
		void Fair(double a_from, Season a_season, Roll&& a_roll)
		{
			const auto  season = static_cast<std::size_t>(a_season);
			const float sky = a_roll();
			weather = sky < 0.40f ? CLEAR : sky < 0.65f ? CLEAREST : sky < 0.88f ? detail::Made("partly") : detail::Made("haze");
			until = a_from + (5.0 + 15.0 * a_roll()) / 24.0;
			std::uint32_t all = 0;
			for (const auto& one : FRONTS) {
				all += one.often[season];
			}
			auto at = static_cast<std::uint32_t>(a_roll() * static_cast<float>(all));
			front = 0;
			for (std::size_t i = 0; i < FRONTS.size(); ++i) {
				if (FRONTS[i].often[season] == 0) {
					continue;
				}
				front = i;
				if (at < FRONTS[i].often[season]) {
					break;
				}
				at -= FRONTS[i].often[season];
			}
		}

		Phase         phase = Phase::kFair;
		std::size_t   front = 0;
		std::uint32_t weather = 0;
		double        since = 0.0;
		double        until = 0.0;
	};
}

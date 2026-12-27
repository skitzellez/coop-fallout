#pragma once

#include "game/SkyRules.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

// Snow for the Commonwealth, which has none. Three weathers of Fallout4.esm that nothing in the game uses (leftover backups:
// no region, climate, script or quest names them) are made into snow in memory as the game's data is ready: no plugin, so no
// load order to agree on, the same form ID in every player's game, and nothing in a save but a weather of the game's own.
// The flakes are our own, falling as the engine's rain does, only slowly: its snow kind (Skyrim's, still there) falls through
// roofs, while rain is kept out from under them; and the wind draws rain out into streaks, which makes the blizzard one. Kept free of the game (tests/SnowRulesTests.cpp); src/game/Snow.cpp does it.
namespace SnowRules
{
	enum class Kind : std::uint8_t
	{
		kLight,
		kSnow,
		kBlizzard,
	};

	struct Look
	{
		Kind             kind;
		std::string_view key;
		std::uint32_t    weather;    // the unused weather it is made of
		// The falling flakes, in the order the engine keeps them.
		float            fall;       // units a second
		float            spin;
		float            size;
		float            density;
		std::uint8_t     wind;       // 0 to 255
		std::uint8_t     turbulence;
		float            fogDay;     // where the fog is full, by day
		float            fogNight;
		float            fogNear;
		float            fogPower;   // under 1: thick from close by already
		float            white;      // how far the fog goes to white, 0 to 1
		float            hidden;     // how far the sky goes to the fog's color, 0 to 1
	};

	// Plants sway as fast as the weather's turbulence says (0.5 to 4 times a second, +6BE170), and
	// the game's own weathers stay near 50 of 255: past this trees shake like a film run too fast (a player's report).
	[[nodiscard]] constexpr std::uint8_t Sway(std::uint8_t a_turbulence)
	{
		return (std::min)(a_turbulence, std::uint8_t{ 60 });
	}

	// The box around the player the flakes are in, a side (the engine's rain: 1200), and how many of them fill it as
	// densely as before; the engine draws 40 boxes of 1000 at most (+4A84B0).
	inline constexpr std::uint32_t BOX = 1800;
	[[nodiscard]] constexpr float Filled(float a_density)
	{
		constexpr float WIDER = static_cast<float>(BOX) / 1200.0f;
		return (std::min)(a_density * WIDER * WIDER * WIDER, 40.0f);
	}

	// What roofs keep out is found by looking along the way the flakes fall (+6B7A30, +6B89E0). Slow flakes in a strong wind
	// fall at up to 58 degrees, and a tall house then keeps the snow from the whole street behind it. So the look is steeper than
	// the flakes: as steep as this many units sideways for each one down, at most.
	inline constexpr float COVER_SLANT = 0.15f;
	struct Way
	{
		float x;
		float y;
		float z;  // below 0: down
	};
	[[nodiscard]] inline Way CoverWay(const Way& a_fall)
	{
		const float side = std::hypot(a_fall.x, a_fall.y);
		if (!(a_fall.z < 0.0f) || !(side > COVER_SLANT * -a_fall.z)) {
			return a_fall;
		}
		const float down = 1.0f / std::hypot(1.0f, COVER_SLANT);
		const float part = COVER_SLANT * down / side;
		return { a_fall.x * part, a_fall.y * part, -down };
	}

	// Where the box of flakes stands along one axis. The engine moves it with fmod(fall - eye, box) (+4A84B0), which is below 0
	// wherever the player's coordinate is positive; the shader's set-up takes the box's middle from it (+2245910: half a box
	// along the view, either way), and the shader wraps a flake by its fraction with its sign kept: those below 0 land a whole
	// box behind, and up to all of one side of the view has nothing falling. Rain is too fast for that to be seen; snow
	// isn't. Whole boxes further on it is the same place to the shader, and never below 0: one to two boxes, for the middle.
	[[nodiscard]] constexpr float Ahead(float a_offset, float a_box)
	{
		return a_offset + (a_offset < 0.0f ? 2.0f : 1.0f) * a_box;
	}

	// The shader draws a drop from where it is to where it was a fifteenth of a second ago. A flake is seen, not smeared: this
	// much of that.
	inline constexpr float STREAK = 0.25f;

	inline constexpr std::array LOOKS{
		Look{ Kind::kLight, "light", 0x002392A5, 60.0f, 0.0f, 1.2f, 6.0f, 8, 20, 60000.0f, 40000.0f, 300.0f, 0.45f, 0.35f, 0.35f },
		Look{ Kind::kSnow, "snow", 0x0020F46C, 85.0f, 0.0f, 1.5f, 13.0f, 25, 40, 17000.0f, 14000.0f, 0.0f, 0.55f, 0.55f, 0.65f },
		Look{ Kind::kBlizzard, "blizzard", 0x002392A2, 280.0f, 0.0f, 1.5f, 24.0f, 230, 200, 2600.0f, 2400.0f, -150.0f, 0.50f, 0.80f, 0.97f },
	};

	[[nodiscard]] constexpr const Look* Of(std::uint32_t a_weather)
	{
		for (const auto& look : LOOKS) {
			if (look.weather == a_weather) {
				return &look;
			}
		}
		return nullptr;
	}

	// The weathers the host may pick (sWeather): the game's own, or one that stays until another is picked.
	struct Choice
	{
		std::string_view key;
		std::uint32_t    weather;  // 0: the game's own
	};

	inline constexpr std::string_view REAL = "real";

	inline constexpr std::array CHOICES{
		Choice{ "game", 0 },
		Choice{ "clear", 0x0002B52A },
		Choice{ "overcast", 0x001C8556 },
		Choice{ "fog", 0x001C3473 },
		Choice{ "rain", 0x001CA7E4 },
		Choice{ "radstorm", 0x001C3D5E },
		Choice{ "light", 0x002392A5 },
		Choice{ "snow", 0x0020F46C },
		Choice{ "blizzard", 0x002392A2 },
		Choice{ REAL, 0 },  // the forecast's (SkyRules::Forecast), by the season
		Choice{ "partly", SkyRules::Named("partly")->weather },
		Choice{ "haze", SkyRules::Named("haze")->weather },
		Choice{ "groundfog", SkyRules::Named("groundfog")->weather },
		Choice{ "densefog", SkyRules::Named("densefog")->weather },
		Choice{ "smoke", SkyRules::Named("smoke")->weather },
		Choice{ "heat", SkyRules::Named("heat")->weather },
		Choice{ "cold", SkyRules::Named("cold")->weather },
		Choice{ "redsky", SkyRules::Named("redsky")->weather },
		Choice{ "windy", SkyRules::Named("windy")->weather },
		Choice{ "drizzle", SkyRules::Named("drizzle")->weather },
		Choice{ "showers", SkyRules::Named("showers")->weather },
		Choice{ "downpour", SkyRules::Named("downpour")->weather },
		Choice{ "thunder", SkyRules::Named("thunder")->weather },
		Choice{ "hurricane", SkyRules::Named("hurricane")->weather },
		Choice{ "drystorm", SkyRules::Named("drystorm")->weather },
		Choice{ "icerain", SkyRules::Named("icerain")->weather },
		Choice{ "sleet", SkyRules::Named("sleet")->weather },
		Choice{ "hail", SkyRules::Named("hail")->weather },
		Choice{ "thundersnow", SkyRules::Named("thundersnow")->weather },
		Choice{ "blowing", SkyRules::Named("blowing")->weather },
		Choice{ "dust", SkyRules::Named("dust")->weather },
		Choice{ "sandwall", SkyRules::Named("sandwall")->weather },
		Choice{ "ash", SkyRules::Named("ash")->weather },
		Choice{ "radsnow", SkyRules::Named("radsnow")->weather },
		Choice{ "aurora", SkyRules::Named("aurora")->weather },
		Choice{ "rainbow", SkyRules::Named("rainbow")->weather },
		Choice{ "tornado", SkyRules::Named("tornado")->weather },
	};

	[[nodiscard]] constexpr const Choice* ChoiceOf(std::string_view a_key)
	{
		for (const auto& choice : CHOICES) {
			if (choice.key == a_key) {
				return &choice;
			}
		}
		return nullptr;
	}

	// One of the weathers we made: snow or another.
	[[nodiscard]] constexpr bool Made(std::uint32_t a_weather) { return Of(a_weather) || SkyRules::Of(a_weather); }

	// How often the game's own change of weather becomes snow (sSnow), 0 to 1. Nothing for a word that is none of them.
	[[nodiscard]] constexpr std::optional<float> ChanceOf(std::string_view a_key)
	{
		return a_key == "off"       ? std::optional{ 0.0f } :
		       a_key == "rare"      ? std::optional{ 0.12f } :
		       a_key == "sometimes" ? std::optional{ 0.30f } :
		       a_key == "often"     ? std::optional{ 0.60f } :
		                              std::nullopt;
	}

	constexpr std::uint32_t RADSTORM = 0x001C3D5E;  // the Glowing Sea's, and what drifts out of it: never snowed over

	// The host's sky: what it shows, what is forced over it (0: none), and the game's days so far.
	struct Sky
	{
		std::uint32_t weather = 0;
		std::uint32_t forced = 0;
		double        days = 0.0;
	};

	enum class Step : std::uint8_t
	{
		kNone,
		kSet,      // change to `weather`, forced
		kHold,     // keep it: its time starts again
		kRelease,  // let ours go: the game picks its own
	};

	struct Action
	{
		Step          step = Step::kNone;
		std::uint32_t weather = 0;

		bool operator==(const Action&) const = default;
	};

	// What the host's game does about its weather, looked at once a second outdoors. A snowfall takes the place of a weather
	// the game itself changes to, by chance; it lasts a few hours of the game's, then the game picks again (and that pick is
	// left alone, so it doesn't snow for days). A weather forced by anything else (a quest, the console) is never touched.
	class Host
	{
	public:
		// a_roll(): evenly 0 to 1.
		template <class Roll>
		Action Decide(const Sky& a_sky, std::uint32_t a_picked, float a_chance, Roll&& a_roll)
		{
			if (a_sky.weather == 0) {
				return {};
			}
			// Snow of ours a save held, or one picked before: taken on, so that it ends.
			if (ours == 0 && a_sky.forced != 0 && Made(a_sky.forced)) {
				ours = a_sky.forced;
				until = a_sky.days + 2.0 / 24.0;
			}
			if (ours != 0 && a_sky.forced != ours) {
				ours = 0;  // let go, or another forced over it
				seen = a_sky.weather;
			}
			if (ours == 0 && a_sky.forced != 0) {
				seen = a_sky.weather;
				return {};
			}
			if (a_picked != 0) {
				picked = true;
				if (ours == a_picked) {
					return { Step::kHold, ours };
				}
				ours = a_picked;
				return { Step::kSet, ours };
			}
			if (ours != 0) {
				if (picked || a_sky.days >= until || (a_chance <= 0.0f && Of(ours))) {
					picked = false;
					ours = 0;
					seen = 0;
					rested = false;
					return { Step::kRelease, 0 };
				}
				return { Step::kHold, ours };
			}
			picked = false;
			if (a_sky.weather == seen) {
				return {};
			}
			if (Made(a_sky.weather)) {
				return {};  // a snowfall just let go, still in the sky until the game picks
			}
			const bool first = seen == 0;  // as we arrived, or the first after a snowfall
			seen = a_sky.weather;
			if (first && !rested) {
				rested = true;
				return {};
			}
			if (a_chance <= 0.0f || a_sky.weather == RADSTORM || a_roll() >= a_chance) {
				return {};
			}
			const float kind = a_roll();
			const auto& look = LOOKS[kind < 0.45f ? 0 : kind < 0.85f ? 1 : 2];
			const float hours = look.kind == Kind::kBlizzard ? 2.0f + 2.0f * a_roll() : 3.0f + 5.0f * a_roll();
			ours = look.weather;
			until = a_sky.days + hours / 24.0;
			return { Step::kSet, ours };
		}

		// Ours, let go of (the session is over, another player's sky leads); 0: none.
		std::uint32_t Forget()
		{
			const auto was = ours;
			*this = {};
			return was;
		}

		[[nodiscard]] std::uint32_t Ours() const { return ours; }

	private:
		std::uint32_t ours = 0;
		std::uint32_t seen = 0;
		double        until = 0.0;
		bool          picked = false;  // ours was picked by hand
		bool          rested = false;  // the first weather was let be
	};

	// One color (0x00BBGGRR) without a_part of its hue: a grey day's.
	[[nodiscard]] constexpr std::uint32_t Greyer(std::uint32_t a_color, float a_part)
	{
		const auto of = [&](int a_shift) { return static_cast<float>((a_color >> a_shift) & 0xFF); };
		const float grey = of(0) * 0.30f + of(8) * 0.55f + of(16) * 0.15f;
		const auto  mix = [&](int a_shift) { return static_cast<std::uint32_t>(std::clamp(of(a_shift) + (grey - of(a_shift)) * a_part + 0.5f, 0.0f, 255.0f)) << a_shift; };
		return mix(0) | mix(8) | mix(16) | (a_color & 0xFF000000u);
	}

	// One color a_part of the way to another.
	[[nodiscard]] constexpr std::uint32_t Toward(std::uint32_t a_color, std::uint32_t a_to, float a_part)
	{
		const auto mix = [&](int a_shift) {
			const float from = static_cast<float>((a_color >> a_shift) & 0xFF);
			return static_cast<std::uint32_t>(std::clamp(from + (static_cast<float>((a_to >> a_shift) & 0xFF) - from) * a_part + 0.5f, 0.0f, 255.0f)) << a_shift;
		};
		return mix(0) | mix(8) | mix(16) | (a_color & 0xFF000000u);
	}

	// One color (0x00BBGGRR) a_part of the way to a pale grey-blue of the same time's brightness, at most a_top.
	[[nodiscard]] constexpr std::uint32_t Paler(std::uint32_t a_color, float a_part, float a_top)
	{
		const auto mix = [&](int a_shift, float a_to) {
			const float from = static_cast<float>((a_color >> a_shift) & 0xFF);
			return static_cast<std::uint32_t>(std::clamp(from + (a_to * a_top - from) * a_part, 0.0f, 255.0f)) << a_shift;
		};
		return mix(0, 205.0f) | mix(8, 213.0f) | mix(16, 222.0f) | (a_color & 0xFF000000u);
	}
}

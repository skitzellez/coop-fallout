#include "game/Snow.h"

#include "Config.h"
#include "game/HookChain.h"
#include "game/SkyShow.h"
#include "game/SnowRules.h"
#include "game/WeatherFollow.h"
#include "game/WorldClock.h"

namespace Snow
{
	namespace
	{
		using SnowRules::Look;
		using Data = RE::TESWeather::WeatherData;
		using Flag = RE::TESWeather::WeatherDataFlags;

		constexpr std::uint32_t RAIN = 0x00126FF2;  // the engine's own falling rain, whose form ours are copies of
		constexpr std::uint32_t SKY = 0x001C8556;   // CommonwealthOvercast: the grey sky all three have
		constexpr auto          FLAKES = "Effects\\COOPSnowflakes.BGEM";
		constexpr auto          ASH = "Effects\\COOPAsh.BGEM";

		// The settings of a BGSShaderParticleGeometryData, in the engine's order (as Skyrim's).
		enum Setting : std::uint32_t
		{
			kGravity,
			kRotation,
			kSizeX,
			kSizeY,
			kCenterMin,
			kCenterMax,
			kStartRotation,
			kColumns,
			kRows,
			kType,  // 0 rain, 1 snow
			kBox,
			kDensity,
			kSettings,
		};
		constexpr std::uint32_t TYPE_RAIN = 0;  // the snow kind falls through roofs (SnowRules.h)

		constexpr std::uint32_t COMMONWEALTH = 0x0000003C;
		constexpr std::uint32_t DIAMOND_CITY = 0x00000F94;
		constexpr std::uint32_t GOODNEIGHBOR = 0x00054BD5;
		constexpr auto          LOOK = std::chrono::seconds(1);

		int                                   made = 0;
		SnowRules::Host                       leading;
		SkyRules::Forecast                    forecast;
		std::chrono::steady_clock::time_point nextLook{};
		std::uint32_t                         sets = 0;
		bool                                  indoors = false;  // ours was let go for being inside

		std::chrono::steady_clock::time_point lastFrame{};

		// What falls as rain does wets everything (the engine's Precipitation update adds to its wetness each frame), snow of
		// ours too. Asked once a second (Frame). While it is the sky's weather, in every player's game, that is taken back and what was wet dries.
		void KeepDry(float a_seconds)
		{
			const auto sky = RE::Sky::GetSingleton();
			if (!sky || !sky->precip || !sky->currentWeather) {
				return;
			}
			const auto weather = sky->currentWeather->GetFormID();
			const auto other = SkyRules::Of(weather);
			if (!SnowRules::Of(weather) && !(other && other->fall.dry)) {
				return;
			}
			constexpr std::ptrdiff_t WETNESS = 0x9C;  // 0 to 1
			constexpr float          WETS = 0.03f;    // fWetSpeed:LightingShader, a second
			constexpr float          DRIES = 0.02f;   // fDrySpeed:LightingShader
			auto&                    wet = *reinterpret_cast<float*>(reinterpret_cast<std::byte*>(sky->precip) + WETNESS);
			wet = (std::max)(0.0f, wet - (WETS + DRIES) * std::clamp(a_seconds, 0.0f, 2.0f));
		}

		// What roofs keep out (the engine's cover map): the camera that draws it looks along the way the rain falls, which
		// Precipitation's update leaves in three floats (+31F1A58, IDs 4799580 to 4799582). Ours goes in front of the function
		// that aims it (+6B89E0, ID 2208824), at both its calls, and makes that way steeper while a weather of ours is up
		// (SnowRules::CoverWay). The update writes it anew each frame.
		const REL::ID COVER_WAY{ 4799580 };
		const REL::ID AIM_COVER{ 2208824 };
		using AimCoverFn = void (*)(void*, void*);
		AimCoverFn    originalAim = nullptr;
		std::uint32_t steeper = 0;
		std::uint32_t aims = 0;        // the cover map aimed, in any weather
		SnowRules::Way lastWay{};     // as the engine had it, the last time
		float          lastBox = 0.0f;

		// Whether a_weather is one of ours that something falls from.
		bool Ours(const RE::TESWeather* a_weather)
		{
			const auto id = a_weather ? a_weather->GetFormID() : 0u;
			return id != 0 && (SnowRules::Of(id) || SkyRules::Of(id));
		}

		void AimCover(void* a_this, void* a_camera)
		{
			const auto sky = RE::Sky::GetSingleton();
			++aims;
			lastWay = *reinterpret_cast<SnowRules::Way*>(COVER_WAY.address());
			if (sky && (Ours(sky->currentWeather) || Ours(sky->lastWeather))) {
				auto&      way = *reinterpret_cast<SnowRules::Way*>(COVER_WAY.address());
				const auto to = SnowRules::CoverWay(way);
				steeper += to.x != way.x || to.y != way.y ? 1 : 0;
				way = to;
			}
			originalAim(a_this, a_camera);
		}

		// The box of what falls, set for the shader each frame (+4A84B0, ID 2199832, called from +6B9510+CB, ID 2208830). After
		// the engine's work its place is made one the shader wraps right (SnowRules::Ahead: rain gains by it too), and what falls
		// dry in a weather of ours is drawn short, not as a streak.
		const REL::ID PLACE_FLAKES{ 2199832 };
		using PlaceFlakesFn = void (*)(void*, void*, float, float, float, float, float);
		PlaceFlakesFn originalPlace = nullptr;
		const REL::ID LIGHTING{ 2712479 };     // +3E5DF60: a pointer; the sky's wetness is at +2F8 of what it points to
		const REL::ID COVER_PLACE{ 2713095 };  // +3E71540: the cover map's matrix, as last drawn
		std::uint32_t mended = 0;

		void PlaceFlakes(void* a_geometry, void* a_camera, float a_seconds, float a_box, float a_density, float a_wind, float a_angle)
		{
			lastBox = a_box;
			originalPlace(a_geometry, a_camera, a_seconds, a_box, a_density, a_wind, a_angle);
			if (!a_geometry || !a_camera) {
				return;
			}
			const auto property = *reinterpret_cast<std::byte**>(static_cast<std::byte*>(a_geometry) + 0x138);
			const auto emitter = property ? *reinterpret_cast<std::byte**>(property + 0x70) : nullptr;
			if (!emitter) {
				return;
			}
			const auto offset = reinterpret_cast<float*>(emitter + 0xF28);  // its place, x y z
			const auto way = reinterpret_cast<float*>(emitter + 0xF34);     // the way it fell in a fifteenth of a second
			const auto sky = RE::Sky::GetSingleton();
			// What falls from the weather before (it fades out for minutes): the engine draws the cover map anew only for what
			// falls now, or while something is wet (+6B73B0, +6B8350), so once the player turns, the map of a while ago hides
			// flakes in the open. A trace of wet, too little to see, keeps it drawn, and its place goes to these flakes too.
			const bool fading = sky && sky->precip && a_geometry == *reinterpret_cast<void**>(reinterpret_cast<std::byte*>(sky->precip) + 0x88);
			if (fading) {
				constexpr float TRACE = 0.0005f;
				auto&           wet = *reinterpret_cast<float*>(*reinterpret_cast<std::byte**>(LIGHTING.address()) + 0x2F8);
				wet = (std::max)(wet, TRACE);
				std::memcpy(emitter + 0xED0, reinterpret_cast<const void*>(COVER_PLACE.address()), 16 * sizeof(float));
			}
			const auto from = !sky ? nullptr : fading && sky->lastWeather ? sky->lastWeather : sky->currentWeather;
			const auto weather = from ? from->GetFormID() : 0u;
			const auto other = SkyRules::Of(weather);
			const bool flakes = SnowRules::Of(weather) || (other && other->fall.dry);
			for (int i = 0; i < 3; ++i) {
				mended += offset[i] < 0.0f ? 1 : 0;
				offset[i] = SnowRules::Ahead(offset[i], a_box);
				way[i] *= flakes ? SnowRules::STREAK : 1.0f;
			}
		}

		void HookPlace()
		{
			constexpr std::size_t CALL_STUB = 14;
			const auto            call = HookChain::Site(2208830, 0xCB, PLACE_FLAKES.address());
			const auto            found = HookChain::AtCall(call, PLACE_FLAKES.address());
			auto&                 trampoline = REL::GetTrampoline();
			if (!found.Chains() || trampoline.free_size() < CALL_STUB) {
				REX::WARN("Snow: the box of flakes is not placed where 1.11.240 does it, or there is no room: parts of the view can stay without snow");
				return;
			}
			HookChain::Note(found, "Snow: the box of flakes");
			originalPlace = reinterpret_cast<PlaceFlakesFn>(found.target);
			trampoline.write_call<5>(call, &PlaceFlakes);
		}

		void HookCover()
		{
			constexpr std::size_t CALL_STUB = 14;  // what a write_call<5> takes of the trampoline
			struct Site
			{
				REL::ID     function;
				std::size_t call;
			};
			const std::array sites{ Site{ REL::ID(2208812), 0x17F }, Site{ REL::ID(2208823), 0x4A } };  // +6B7360, +6B8350
			std::array<std::uintptr_t, 2>   at{};
			std::array<HookChain::Found, 2> found{};
			for (std::size_t i = 0; i < sites.size(); ++i) {
				at[i] = HookChain::Site(sites[i].function.id(), sites[i].call, AIM_COVER.address());
				found[i] = HookChain::AtCall(at[i], AIM_COVER.address());
			}
			auto& trampoline = REL::GetTrampoline();
			if (!found[0].Chains() || !found[1].Chains() || found[0].function != found[1].function || trampoline.free_size() < CALL_STUB * sites.size()) {
				REX::WARN("Snow: the cover map's aim is not where 1.11.240 has it, or there is no room: tall houses keep slanted snow off whole streets");
				return;
			}
			for (std::size_t i = 0; i < sites.size(); ++i) {
				HookChain::Note(found[i], "Snow: the cover map's aim");
				originalAim = reinterpret_cast<AimCoverFn>(found[i].target);
				trampoline.write_call<5>(at[i], &AimCover);
			}
		}

		// Out in the Commonwealth, where the sky is the one the weathers are for.
		bool Outdoors()
		{
			const auto player = RE::PlayerCharacter::GetSingleton();
			const auto cell = player ? player->GetParentCell() : nullptr;
			const auto world = cell && !cell->IsInterior() && cell->worldSpace ? cell->worldSpace->GetFormID() : 0u;
			return world == COMMONWEALTH || world == DIAMOND_CITY || world == GOODNEIGHBOR;
		}

		// Falling snow: a copy of the engine's rain that is no form of the game's (in no table, never saved, never freed: the
		// weathers hold it for as long as the game runs).
		RE::BGSShaderParticleGeometryData* MakeFlakes(const RE::BGSShaderParticleGeometryData* a_rain, const Look& a_look)
		{
			const auto memory = static_cast<std::byte*>(::operator new(sizeof(RE::BGSShaderParticleGeometryData), std::align_val_t{ 16 }));
			std::memcpy(memory, a_rain, sizeof(RE::BGSShaderParticleGeometryData));
			const auto copy = reinterpret_cast<RE::BGSShaderParticleGeometryData*>(memory);
			::new (static_cast<void*>(&copy->data)) RE::BSTArray<RE::SETTING_VALUE>();
			::new (static_cast<void*>(&copy->materialName)) RE::BSFixedString(a_rain->materialName.empty() ? "" : FLAKES);
			::new (static_cast<void*>(&copy->particleTexture.textureName)) RE::BSFixedString(a_rain->particleTexture.textureName.empty() ? "" : FLAKES);
			for (std::uint32_t i = 0; i < kSettings; ++i) {
				copy->data.push_back(a_rain->data[i]);
			}
			copy->data[kGravity].f = a_look.fall;
			copy->data[kRotation].f = a_look.spin;
			copy->data[kSizeX].f = a_look.size;
			copy->data[kSizeY].f = a_look.size;
			copy->data[kStartRotation].f = 180.0f;
			copy->data[kColumns].u = 4;
			copy->data[kRows].u = 2;
			copy->data[kType].u = TYPE_RAIN;
			copy->data[kBox].u = SnowRules::BOX;
			copy->data[kDensity].f = SnowRules::Filled(a_look.density);
			return copy;
		}

		// By night the engine draws the fog on things brighter than the same color in the sky: the sky a fog hides is made
		// lighter by this (negative: SkyRules::Darker), or trees stand white before a black one.
		constexpr float NIGHT_VEIL = -0.75f;

		// The sky, light and fog of another weather: everything of its look but what falls from it, its sounds and its effects.
		void TakeSky(RE::TESWeather* a_to, const RE::TESWeather* a_from)
		{
			for (std::size_t i = 0; i < std::size(a_to->cloudTexture); ++i) {
				a_to->cloudTexture[i].textureName = a_from->cloudTexture[i].textureName;
			}
			const auto copy = [](auto& a_out, const auto& a_in) { std::memcpy(&a_out, &a_in, sizeof(a_out)); };
			copy(a_to->cloudLayerSpeedY, a_from->cloudLayerSpeedY);
			copy(a_to->cloudLayerSpeedX, a_from->cloudLayerSpeedX);
			copy(a_to->cloudColorData, a_from->cloudColorData);
			copy(a_to->cloudAlpha, a_from->cloudAlpha);
			a_to->cloudLayerDisabledBits = a_from->cloudLayerDisabledBits;
			a_to->numCloudLayers = a_from->numCloudLayers;
			copy(a_to->weatherData, a_from->weatherData);
			copy(a_to->fogData, a_from->fogData);
			copy(a_to->colorData, a_from->colorData);
			copy(a_to->fogColorScales, a_from->fogColorScales);
			copy(a_to->imageSpace, a_from->imageSpace);
			copy(a_to->godRays, a_from->godRays);
			copy(a_to->directionalAmbientLightingColors, a_from->directionalAmbientLightingColors);
		}

		void Dress(RE::TESWeather* a_weather, const Look& a_look, RE::BGSShaderParticleGeometryData* a_flakes)
		{
			const auto set = [&](Data a_what, int a_value) { a_weather->weatherData[static_cast<std::size_t>(a_what)] = static_cast<std::int8_t>(a_value); };
			a_weather->precipitationData = a_flakes;
			set(Data::kWindSpeed, a_look.wind);
			set(Data::kWindTurbulence, SnowRules::Sway(a_look.turbulence));
			set(Data::kBeginPrecip, 0x80);
			set(Data::kEndPrecip, 0xFF);
			set(Data::kBeginThunder, 0);
			set(Data::kEndThunder, 0);
			set(Data::kThunderFreq, 0xFF);
			// Snow, kept out from under roofs as rain is. Not rainy: nothing gets wet, and people don't run for shelter.
			set(Data::kFlags, static_cast<int>(Flag::kSnow) | static_cast<int>(Flag::kRainOcclusion));
			// Fog: near and far, by day and by night; then its powers, and its most.
			a_weather->fogData[0] = a_look.fogNear;
			a_weather->fogData[1] = a_look.fogDay;
			a_weather->fogData[2] = a_look.fogNear;
			a_weather->fogData[3] = a_look.fogNight;
			a_weather->fogData[4] = a_look.fogPower;
			a_weather->fogData[5] = a_look.fogPower;
			constexpr float GREY = 0.70f;  // the overcast sky is a blue one
			for (auto& times : a_weather->colorData) {
				for (auto& color : times) {
					color = SnowRules::Greyer(color, GREY);
				}
			}
			constexpr std::array            FOG_COLORS{ 1, 12 };     // near and far
			constexpr std::array            SKY_COLORS{ 0, 7, 8 };   // its top, its foot and the horizon
			constexpr std::array<float, 8> BRIGHT{ 0.42f, 0.66f, 0.42f, 0.07f, 0.18f, 0.60f, 0.60f, 0.18f };  // ColorTime's
			for (std::size_t time = 0; time < BRIGHT.size(); ++time) {
				for (const auto color : FOG_COLORS) {
					auto& value = a_weather->colorData[color][time];
					value = SnowRules::Paler(value, a_look.white, BRIGHT[time]);
				}
				const auto fog = a_weather->colorData[12][time];
				const auto veil = time == 3 || time == 4 || time == 7 ? SkyRules::Darker(fog, NIGHT_VEIL) : fog;
				for (const auto color : SKY_COLORS) {
					auto& value = a_weather->colorData[color][time];
					value = SnowRules::Toward(value, veil, a_look.hidden);
				}
				for (auto& layer : a_weather->cloudColorData) {
					layer[time] = SnowRules::Toward(SnowRules::Greyer(layer[time], GREY), veil, a_look.hidden);
				}
				// The light from all round: seven colors, then a number of its own.
				std::array<std::uint32_t, 7> around;
				auto&                        light = a_weather->directionalAmbientLightingColors[time];
				static_assert(sizeof(light) == 0x20);
				std::memcpy(around.data(), &light, sizeof(around));
				for (auto& color : around) {
					color = SnowRules::Greyer(color, GREY);
				}
				std::memcpy(static_cast<void*>(&light), around.data(), sizeof(around));
			}
		}

		// What falls from a sky (SkyRules::Fall): the engine's drops or our flakes, at its own pace and size.
		RE::BGSShaderParticleGeometryData* MakeFall(const RE::BGSShaderParticleGeometryData* a_rain, const SkyRules::Fall& a_fall)
		{
			if (a_fall.what == SkyRules::Falls::kNothing) {
				return nullptr;
			}
			Look look{};
			look.fall = a_fall.speed;
			look.size = a_fall.size;
			look.density = a_fall.density;
			const auto made = MakeFlakes(a_rain, look);
			made->data[kSizeY].f *= a_fall.tall;
			if (a_fall.what == SkyRules::Falls::kAsh) {
				made->materialName = made->materialName.empty() ? "" : ASH;
				made->particleTexture.textureName = made->particleTexture.textureName.empty() ? "" : ASH;
			}
			if (a_fall.what == SkyRules::Falls::kRain) {
				made->materialName = a_rain->materialName;
				made->particleTexture.textureName = a_rain->particleTexture.textureName;
				made->data[kDensity].f = a_fall.density;  // rain keeps the engine's box: its drops are streaks, too thin to see farther
				for (const auto setting : { kStartRotation, kColumns, kRows, kBox }) {
					made->data[setting] = a_rain->data[setting];
				}
				made->data[kSizeX].f = a_rain->data[kSizeX].f * a_fall.size;
				made->data[kSizeY].f = a_rain->data[kSizeY].f * a_fall.size;
			}
			return made;
		}

		void Hear(RE::TESWeather* a_weather, std::uint32_t a_sound, RE::TESWeather::SoundType a_type)
		{
			const auto form = a_sound != 0 ? RE::TESForm::GetFormByID<RE::BGSSoundDescriptorForm>(a_sound) : nullptr;
			if (!form) {
				return;
			}
			if (const auto sound = RE::malloc<RE::TESWeather::WeatherSound>()) {
				sound->soundForm = form;
				sound->type = a_type;
				a_weather->soundList.push_front(sound);
			}
		}

		void Dress(RE::TESWeather* a_weather, const SkyRules::Sky& a_sky, RE::BGSShaderParticleGeometryData* a_fall)
		{
			const auto set = [&](Data a_what, int a_value) { a_weather->weatherData[static_cast<std::size_t>(a_what)] = static_cast<std::int8_t>(a_value); };
			a_weather->precipitationData = a_fall;
			a_weather->referenceEffect = RE::TESForm::GetFormByID<RE::BGSReferenceEffect>(a_sky.around);
			a_weather->volatilityMult = 1.0f;
			a_weather->visibilityMult = 1.0f;
			for (auto& spell : a_weather->weatherSpellData) {
				spell.spell = nullptr;  // two of the records were radiation storms: ours only look and sound
			}
			set(Data::kWindSpeed, a_sky.wind);
			set(Data::kWindTurbulence, SnowRules::Sway(a_sky.turbulence));
			set(Data::kTransDelta, a_sky.comes);
			set(Data::kBeginPrecip, 0x80);
			set(Data::kEndPrecip, 0xFF);
			set(Data::kBeginThunder, a_sky.thunder ? 0x80 : 0);
			set(Data::kEndThunder, a_sky.thunder ? 0xFF : 0);
			set(Data::kThunderFreq, a_sky.thunder ? a_sky.thunder : 0xFF);
			set(Data::kLightningR, 192);
			set(Data::kLightningG, 208);
			set(Data::kLightningB, 254);
			const auto fall = a_sky.fall.what;
			set(Data::kFlags, fall == SkyRules::Falls::kRain    ? static_cast<int>(Flag::kRainy) | static_cast<int>(Flag::kRainOcclusion) | static_cast<int>(Flag::kHudRain) :
							  fall != SkyRules::Falls::kNothing ? static_cast<int>(Flag::kSnow) | static_cast<int>(Flag::kRainOcclusion) :
							  a_sky.tone.sky > 0.2f            ? static_cast<int>(Flag::kCloudy) :
																 static_cast<int>(Flag::kPleasant));
			if (SkyShow::Has(a_sky.show)) {
				a_weather->aurora.SetModel(std::string(SkyRules::ModelOf(a_sky.show)).c_str());
				if (a_sky.show != SkyRules::Shows::kAurora) {  // it alone waits for the night (+6BEAF0)
					a_weather->weatherData[static_cast<std::size_t>(Data::kFlags)] |= static_cast<std::int8_t>(Flag::kPermAurora);
				}
			}
			a_weather->soundList.clear();
			Hear(a_weather, a_sky.windSound, RE::TESWeather::SoundType::kDefault);
			Hear(a_weather, a_sky.fallSound, RE::TESWeather::SoundType::kPrecipitation);
			if (a_sky.thunder != 0) {
				Hear(a_weather, SkyRules::THUNDER, RE::TESWeather::SoundType::kThunder);
			}
			if (a_sky.fog.day > 0.0f) {
				a_weather->fogData[0] = a_weather->fogData[2] = a_sky.fog.nearest;
				a_weather->fogData[1] = a_sky.fog.day;
				a_weather->fogData[3] = a_sky.fog.night;
				a_weather->fogData[4] = a_weather->fogData[5] = a_sky.fog.power;
			}
			const auto& tone = a_sky.tone;
			// A night is dark enough: a sky that darkens the day leaves it as it is, or nobody sees where they walk.
			const auto  night = [](std::size_t a_time) { return a_time == 3 || a_time == 4 || a_time == 7; };
			const auto  plain = [&](std::uint32_t a_color, std::size_t a_time) {
                return SkyRules::Darker(SnowRules::Greyer(a_color, tone.grey), night(a_time) ? (std::min)(tone.dark, 0.0f) : tone.dark);
			};
			for (auto& times : a_weather->colorData) {
				for (std::size_t time = 0; time < std::size(times); ++time) {
					times[time] = plain(times[time], time);
				}
			}
			constexpr std::array            FOG_COLORS{ 1, 12 };
			constexpr std::array            SKY_COLORS{ 0, 7, 8 };
			constexpr std::array<float, 8> BRIGHT{ 0.50f, 0.80f, 0.50f, 0.07f, 0.20f, 0.70f, 0.70f, 0.20f };  // ColorTime's
			for (std::size_t time = 0; time < BRIGHT.size(); ++time) {
				const bool day = time == 1 || time == 3;
				const bool tints = !tone.dusk || !day;
				const auto tint = SkyRules::Darker(tone.tint, 1.0f - BRIGHT[time]);
				for (const auto color : FOG_COLORS) {
					auto& value = a_weather->colorData[color][time];
					value = SnowRules::Toward(value, tint, tints ? tone.fog : 0.0f);
				}
				const auto  fog = a_weather->colorData[12][time];
				const float hidden = tints ? tone.sky : 0.0f;
				const auto  veil = night(time) ? SkyRules::Darker(fog, NIGHT_VEIL) : fog;
				for (const auto color : SKY_COLORS) {
					auto& value = a_weather->colorData[color][time];
					value = SnowRules::Toward(value, veil, hidden);
				}
				for (auto& layer : a_weather->cloudColorData) {
					layer[time] = SnowRules::Toward(plain(layer[time], time), veil, hidden);
				}
				std::array<std::uint32_t, 7> around;
				auto&                        light = a_weather->directionalAmbientLightingColors[time];
				std::memcpy(around.data(), &light, sizeof(around));
				for (auto& color : around) {
					color = plain(color, time);
				}
				std::memcpy(static_cast<void*>(&light), around.data(), sizeof(around));
			}
		}
	}

	// The sky's stars are a model each climate names. Ours, of the mod's own files, unless turned off or not installed.
	void PutStars()
	{
		constexpr auto DOME = "Sky\\COOPS.nif";
		const auto     data = RE::TESDataHandler::GetSingleton();
		std::error_code none;
		if (!Config::Get().starryNights || !data || !std::filesystem::exists("Data\\Meshes\\Sky\\COOPS.nif", none)) {
			REX::INFO("Snow: the game's own stars ({})", Config::Get().starryNights ? "ours are not installed" : "bStarryNights is off");
			return;
		}
		int climates = 0;
		int others = 0;
		for (const auto climate : data->GetFormArray<RE::TESClimate>()) {
			if (!climate) {
				continue;
			}
			const std::string_view has = climate->nightSky.model.c_str() ? climate->nightSky.model.c_str() : "";
			if (_stricmp(std::string(has).c_str(), "Sky\\Stars.nif") != 0) {
				++others;  // another mod's sky, or none: left alone
				continue;
			}
			climate->nightSky.SetModel(DOME);
			++climates;
		}
		// Ours is drawn brighter than it is to be seen, for more shades in its dark; every weather's star color takes that back.
		constexpr std::size_t STARS = 6;
		constexpr float       DIMMER = 0.62f;
		for (const auto weather : data->GetFormArray<RE::TESWeather>()) {
			for (auto& color : weather->colorData[STARS]) {
				color = SkyRules::Darker(color, DIMMER);
			}
		}
		REX::INFO("Snow: our night sky in {} climates ({} left as they are)", climates, others);
	}

	void OnDataReady()
	{
		PutStars();
		HookCover();
		HookPlace();
		const auto rain = RE::TESForm::GetFormByID<RE::BGSShaderParticleGeometryData>(RAIN);
		if (!rain || rain->data.size() < kSettings) {
			REX::WARN("Snow: the game's rain is not as known ({} settings): no snow", rain ? rain->data.size() : 0);
			return;
		}
		const auto sky = RE::TESForm::GetFormByID<RE::TESWeather>(SKY);
		for (const auto& look : SnowRules::LOOKS) {
			const auto weather = RE::TESForm::GetFormByID<RE::TESWeather>(look.weather);
			if (!weather || weather->precipitationData) {
				REX::WARN("Snow: weather {:08X} is {}: no {} snow", look.weather, weather ? "another mod's rain" : "not here", look.key);
				continue;
			}
			if (sky) {
				TakeSky(weather, sky);
			}
			Dress(weather, look, MakeFlakes(rain, look));
			++made;
		}
		int skies = 0;
		for (const auto& look : SkyRules::SKIES) {
			const auto weather = RE::TESForm::GetFormByID<RE::TESWeather>(look.weather);
			const auto from = RE::TESForm::GetFormByID<RE::TESWeather>(look.from);
			if (!weather || !from) {
				REX::WARN("Snow: weather {:08X} or {:08X} is not here: no {}", look.weather, look.from, look.key);
				continue;
			}
			TakeSky(weather, from);
			weather->aurora.model = from->aurora.model;
			Dress(weather, look, MakeFall(rain, look.fall));
			++skies;
		}
		REX::INFO("Snow: {} of {} other weathers made", skies, SkyRules::SKIES.size());
		REX::INFO("Snow: {} of {} snow weathers made (rain's material '{}', texture '{}')", made, SnowRules::LOOKS.size(), rain->materialName.c_str(),
			rain->particleTexture.textureName.c_str());
	}

	void Frame(bool a_leads)
	{
		const auto now = std::chrono::steady_clock::now();
		KeepDry(std::chrono::duration<float>(now - std::exchange(lastFrame, now)).count());
		if (const auto host = WorldClock::HostDays(), days = host ? host : WorldClock::OwnDays(); days) {
			SkyShow::Frame(*days);
		}
		if (now < nextLook) {
			return;
		}
		nextLook = now + LOOK;
		const auto sky = RE::Sky::GetSingleton();
		if (!sky || made == 0) {
			return;
		}
		if (!a_leads) {
			Reset();
			return;
		}
		const auto days = WorldClock::OwnDays();
		if (!days || !sky->currentWeather) {
			return;
		}
		const auto ours = leading.Ours();
		if (!Outdoors()) {
			// Forced, it would beat the room's own weather, and snow indoors where a room shows the sky.
			if (ours != 0 && sky->overrideWeather && sky->overrideWeather->GetFormID() == ours) {
				WorldClock::LeaveOutside(sky);
				indoors = true;
				REX::INFO("Snow: {:08X} stays outside", ours);
			}
			return;
		}
		if (std::exchange(indoors, false) && ours != 0 && !sky->overrideWeather) {
			if (const auto weather = RE::TESForm::GetFormByID<RE::TESWeather>(ours)) {
				sky->ForceWeather(weather, true);  // outside again: as we left it
				REX::INFO("Snow: {:08X} again, outside", ours);
			}
		}
		static std::minstd_rand               dice{ std::random_device{}() };
		std::uniform_real_distribution<float> even{ 0.0f, 1.0f };
		const auto&                           config = Config::Get();
		const auto                            choice = SnowRules::ChoiceOf(config.weather);
		const SnowRules::Sky                  has{ sky->currentWeather->GetFormID(), sky->overrideWeather ? sky->overrideWeather->GetFormID() : 0u, *days };
		auto picked = choice ? choice->weather : 0u;
		if (choice && choice->key == SnowRules::REAL) {
			// The Glowing Sea keeps its own weather, and so does a sky something else forced (Decide).
			const bool sea = sky->currentRegion && sky->currentRegion->GetFormID() == WeatherFollow::GLOWING_SEA;
			const auto calendar = RE::Calendar::GetSingleton();
			picked = sea ? 0u : forecast.Now(*days, calendar ? calendar->GetMonth() : 10u, [&] { return even(dice); });
		}
		const auto action = leading.Decide(has, picked, SnowRules::ChanceOf(config.snow).value_or(0.0f), [&] { return even(dice); });
		switch (action.step) {
		case SnowRules::Step::kSet:
			if (const auto weather = RE::TESForm::GetFormByID<RE::TESWeather>(action.weather)) {
				WorldClock::ChangeSky(sky, weather);
				++sets;
				REX::INFO("Snow: the sky changes from {:08X} to {:08X} (sWeather = {}, sSnow = {})", has.weather, action.weather, config.weather, config.snow);
			}
			break;
		case SnowRules::Step::kHold:
			if (!sky->lastWeather) {
				sky->lastWeatherUpdate = sky->currentGameHour;
			}
			break;
		case SnowRules::Step::kRelease:
			sky->ReleaseWeatherOverride();
			REX::INFO("Snow: {:08X} is over; the game picks its own weather", has.weather);
			break;
		default:
			break;
		}
	}

	void Reset()
	{
		const auto ours = leading.Forget();
		const auto sky = RE::Sky::GetSingleton();
		if (ours != 0 && sky && sky->overrideWeather && sky->overrideWeather->GetFormID() == ours) {
			sky->ReleaseWeatherOverride();
			REX::INFO("Snow: {:08X} let go; the game picks its own weather", ours);
		}
	}

	bool Leads()
	{
		return leading.Ours() != 0;
	}

	std::string Describe()
	{
		const auto days = WorldClock::OwnDays();
		return std::format("snow: made={} aims={} way=({:.2f},{:.2f},{:.2f}) box={:.0f} cover={} mended={} ours={:08X} sets={} next={:08X} in={:.1f}h {}", made, aims, lastWay.x, lastWay.y, lastWay.z, lastBox, steeper, mended, leading.Ours(), sets, forecast.Next(),
			days && forecast.Next() != 0 ? (forecast.Until() - *days) * 24.0 : 0.0, SkyShow::Describe());
	}
}

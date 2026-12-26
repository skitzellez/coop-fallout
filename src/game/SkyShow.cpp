#include "game/SkyShow.h"

namespace SkyShow
{
	namespace
	{
		using Shows = SkyRules::Shows;

		float         sunHeight = 0.0f;  // the sine of its height
		float         sunWay = 0.0f;     // degrees from north, by the east
		bool          said = false;
		std::uint32_t shown = 0;
		bool          culled = false;
		float         tornadoAt = 0.0f;   // where it stands, in radians
		float         tornadoWay = 0.0f;  // the same as sunWay

		// How fast each layer's picture goes round, in widths a second.
		constexpr std::array AURORA{ 0.0045f, -0.0060f, 0.0032f, -0.0024f };
		constexpr std::array TORNADO{ -0.035f, -0.22f, -0.42f };  // the cloud it hangs from, the dust at its foot, itself

		RE::NiPoint3 Unit(RE::NiPoint3 a_of)
		{
			const float length = std::sqrt(a_of.x * a_of.x + a_of.y * a_of.y + a_of.z * a_of.z);
			return length > 0.001f ? RE::NiPoint3{ a_of.x / length, a_of.y / length, a_of.z / length } : RE::NiPoint3{ 0.0f, 1.0f, 0.0f };
		}

		// The model's ahead (+Y) to a_to, its right kept level.
		void Turn(RE::NiAVObject* a_root, RE::NiPoint3 a_to)
		{
			const auto ahead = Unit(a_to);
			const auto right = Unit({ ahead.y, -ahead.x, 0.0f });
			const RE::NiPoint3 up{ right.y * ahead.z - right.z * ahead.y, right.z * ahead.x - right.x * ahead.z, right.x * ahead.y - right.y * ahead.x };
			auto& turn = a_root->local.rotate;
			turn.entry[0] = { right.x, right.y, right.z, 0.0f };
			turn.entry[1] = { ahead.x, ahead.y, ahead.z, 0.0f };
			turn.entry[2] = { up.x, up.y, up.z, 0.0f };
		}

		RE::BSShaderMaterial* MaterialOf(RE::NiAVObject* a_shape)
		{
			const auto shape = a_shape ? a_shape->IsGeometry() : nullptr;
			const auto shader = shape ? static_cast<RE::BSShaderProperty*>(shape->properties[1].get()) : nullptr;
			return shader ? shader->material : nullptr;
		}
	}

	bool Has(Shows a_show)
	{
		std::error_code none;
		return a_show != Shows::kNone && std::filesystem::exists(std::format("Data\\Meshes\\{}", SkyRules::ModelOf(a_show)), none);
	}

	void Frame(double a_days)
	{
		const auto sky = RE::Sky::GetSingleton();
		const auto root = sky ? sky->auroraRoot.get() : nullptr;
		if (!root || !sky->root) {
			said = false;
			shown = 0;
			return;
		}
		const auto show = SkyRules::ShowNamed(root->name.c_str() ? root->name.c_str() : "");
		if (show == Shows::kNone) {
			return;  // another mod's
		}
		// Between two weathers with a show each and no blend (a weather set at once), the engine keeps the first's model.
		if (const auto own = sky->currentWeather && !sky->lastWeather ? SkyRules::Of(sky->currentWeather->GetFormID()) : nullptr; own && own->show != Shows::kNone && own->show != show) {
			sky->root->DetachChild(root);
			sky->auroraRoot.reset();  // loaded anew on the sky's next update
			said = false;
			return;
		}
		RE::NiPoint3 sun{ 0.0f, 0.0f, 1.0f };
		if (sky->sun && sky->sun->sunBaseNode) {
			const auto& at = sky->sun->sunBaseNode->world.translate;
			const auto& eye = sky->root->world.translate;
			sun = Unit({ at.x - eye.x, at.y - eye.y, at.z - eye.z });
		}
		sunHeight = sun.z;
		sunWay = std::atan2(sun.x, sun.y) * 57.29578f;
		constexpr float TURN = 6.2831853f;
		const double    seconds = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
		bool            seen = true;
		switch (show) {
		case Shows::kHalo:
			Turn(root, sun);
			seen = sun.z > 0.03f;
			break;
		case Shows::kRainbow:
			Turn(root, { -sun.x, -sun.y, -sun.z });
			seen = sun.z > 0.03f;
			break;
		case Shows::kTornado: {
			// Another place on the horizon each day, and it walks: the same in every player's game.
			const double day = std::floor(a_days);
			const auto   to = static_cast<float>(std::fmod(day * 0.618034, 1.0) + (a_days - day) * 24.0 * 0.03) * TURN;
			// The host's days come in steps, a few seconds apart: it walks there, or stands there at once when far off.
			const float gap = std::remainder(to - tornadoAt, TURN);
			tornadoAt = std::fabs(gap) > 0.1f ? to : tornadoAt + gap * 0.02f;
			const float at = tornadoAt;
			tornadoWay = std::fmod(at * 57.29578f, 360.0f);
			Turn(root, { std::sin(at), std::cos(at), 0.0f });
			break;
		}
		default: {
			const auto sway = static_cast<float>(std::sin(seconds * 0.021)) * 0.10f;
			Turn(root, { std::sin(sway), std::cos(sway), 0.0f });
			break;
		}
		}
		culled = !seen;
		root->SetAppCulled(!seen);
		shown = 0;
		if (const auto node = root->IsNode()) {
			for (std::size_t i = 0; i < node->children.size(); ++i) {
				const auto material = MaterialOf(node->children[static_cast<std::uint16_t>(i)].get());
				if (!material) {
					continue;
				}
				++shown;
				const float speed = show == Shows::kAurora && i < AURORA.size()   ? AURORA[i] :
				                    show == Shows::kTornado && i < TORNADO.size() ? TORNADO[i] :
				                                                                    0.0f;
				const auto  offset = static_cast<float>(std::fmod(seconds * speed, 1.0));
				material->texCoordOffset[0].x = material->texCoordOffset[1].x = offset;
				// The effect shader's base color (+48, after its four falloff numbers): it takes no light of the sky's by itself.
				auto& color = *reinterpret_cast<RE::NiColorA*>(reinterpret_cast<std::byte*>(material) + 0x48);
				if (show == Shows::kAurora) {
					const auto breath = 0.24f + 0.09f * static_cast<float>(std::sin(seconds * (0.11 + 0.037 * static_cast<double>(i)) + 2.1 * static_cast<double>(i)));
					color = { breath, breath, breath, 1.0f };
				} else if (show == Shows::kHalo) {
					color = { 1.45f, 1.45f, 1.45f, 1.0f };
				} else if (show == Shows::kTornado) {
					constexpr std::size_t HORIZON = 8;
					constexpr float       SHADE = 0.42f;  // the funnel is darker than the sky behind it, its dust less so
					const auto&           light = sky->skyColor[HORIZON];
					const float           part = i == 1 ? SHADE * 1.3f : SHADE;
					color = { light.r * part, light.g * part, light.b * part, 1.0f };
				}
				if (!said) {
					const auto numbers = reinterpret_cast<const float*>(reinterpret_cast<const std::byte*>(material) + 0x38);
					REX::INFO("SkyShow: show {} layer {}: scale {:.0f}, material {:.3f} {:.3f} {:.3f} {:.3f} | {:.3f} {:.3f} {:.3f} {:.3f}", std::to_underlying(show), i, root->local.scale,
						numbers[0], numbers[1], numbers[2], numbers[3], numbers[4], numbers[5], numbers[6], numbers[7]);
				}
			}
			said = true;
		}
	}

	std::string Describe()
	{
		return std::format("show: layers={} hidden={} sun={:.2f}@{:.0f} tornado@{:.0f}", shown, culled, sunHeight, sunWay, tornadoWay);
	}
}

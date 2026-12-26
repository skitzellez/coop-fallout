#include "game/UiHealthHud.h"

#include "Config.h"
#include "Text.h"
#include "game/Downed.h"
#include "game/Equipment.h"
#include "game/GameStop.h"
#include "game/HealthBarRules.h"
#include "game/Hud.h"
#include "game/OpenMenus.h"
#include "game/Party.h"
#include "game/PingRules.h"
#include "game/RemotePlayers.h"
#include "net/Session.h"

#include <atomic>
#include <chrono>
#include <format>
#include <limits>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace UiHealthHud
{
	namespace
	{
		using GValue = Scaleform::GFx::Value;
		using Clock = std::chrono::steady_clock;

		constexpr const char* NAME = "F4MPHealthHud";
		constexpr const char* MOVIE = "Interface/F4Multiplayer/HealthHud.swf";
		constexpr auto        SHOW_EVERY = std::chrono::seconds(2);  // the engine rebuilds menus after a load: asked again, not at once
		constexpr const char* HEAD_BONE = "Head";

		// One friend's bar this frame; where it goes on the stage is worked out in the menu's update, which knows the stage.
		struct Bar
		{
			std::uint32_t         id = 0;
			std::string           name;
			std::string           note;  // under the bar: that they are down
			std::uint8_t          health = 100;
			HealthBarRules::Look  look = HealthBarRules::Look::kFine;
			MenuIconPlace::Screen screen;
			float                 distance = 0.0f;
			PingRules::Vec        at;
		};
		struct State
		{
			PingRules::Ray   look;
			std::vector<Bar> bars;
		};

		std::mutex                 stateLock;
		std::optional<State>       nextState;  // under stateLock
		std::atomic<std::uint32_t> applied{ 0 };
		std::atomic<std::uint32_t> shown{ 0 };
		std::atomic<int>           alive{ 0 };
		std::atomic<bool>          noMovie{ false };  // it could not be loaded: not asked for again this run

		// Main thread.
		bool                           asked = false;
		bool                           empty = true;  // the last state had no bars: nothing more to say until there are some
		Clock::time_point              nextShow{};
		Clock::time_point              lastFrame{};
		std::map<std::uint32_t, float> heights;  // each friend's bar above their feet, settled (HealthBarRules::Settle)
		std::string                    described;

		class Panel final : public RE::GameMenuBase
		{
		public:
			Panel()
			{
				++alive;
				// Beside the game's HUD: no pause, cursor, input or menu context.
				menuFlags.set(RE::UI_MENU_FLAGS::kAllowSaving, RE::UI_MENU_FLAGS::kRequiresUpdate);
				depthPriority = RE::UI_DEPTH_PRIORITY::kHUD;
				const auto scaleform = RE::BSScaleformManager::GetSingleton();
				if (!scaleform || !scaleform->LoadMovieEx(*this, MOVIE, "root")) {
					REX::ERROR("UiHealthHud: {} could not be loaded; is it in Data/Interface? no health bars over friends", MOVIE);
					noMovie = true;
				}
			}

			~Panel() override
			{
				--alive;
				shown = 0;
			}

			// Flash objects are written only here. Nothing is written while the UI is held (UiHold.h).
			void AdvanceMovie(float a_timeDelta, std::uint64_t a_time) override
			{
				if (uiMovie && Hud::IsSettled()) {
					std::optional<State> state;
					{
						std::scoped_lock l{ stateLock };
						state.swap(nextState);
					}
					if (state) {
						Draw(*state);
					}
				}
				GameMenuBase::AdvanceMovie(a_timeDelta, a_time);
			}

		private:
			void Draw(const State& a_state)
			{
				const auto                 frame = uiMovie->GetVisibleFrameRect();
				const MenuIconPlace::Stage stage{ frame.x1, frame.y1, frame.x2, frame.y2 };
				GValue                     values;
				uiMovie->CreateArray(&values);
				std::uint32_t count = 0;
				for (const auto& bar : a_state.bars) {
					auto spot = HealthBarRules::Place(bar.screen, bar.distance, stage);
					// One who is down and out of view waits at the edge of the screen, on the side to turn to.
					if (!spot.shown && bar.look == HealthBarRules::Look::kDown && bar.distance <= MenuIconPlace::MAX_DISTANCE) {
						if (const auto edge = PingRules::Place(a_state.look, bar.at, { bar.screen.x, bar.screen.y, bar.screen.z }, { stage.left, stage.top, stage.right, stage.bottom })) {
							spot = { .shown = true, .x = edge->x, .y = edge->y, .scale = 0.8f };
						}
					}
					if (!spot.shown) {
						continue;
					}
					// HealthHud.as's FIELDS, in its order.
					values.PushBack(GValue(static_cast<double>(bar.id)));
					values.PushBack(GValue(bar.name.c_str()));
					values.PushBack(GValue(static_cast<double>(bar.health)));
					values.PushBack(GValue(static_cast<double>(std::to_underlying(bar.look))));
					values.PushBack(GValue(static_cast<double>(spot.x)));
					values.PushBack(GValue(static_cast<double>(spot.y)));
					values.PushBack(GValue(static_cast<double>(spot.scale)));
					values.PushBack(GValue(bar.note.c_str()));
					++count;
				}
				if (!menuObj.Invoke("SetBars", nullptr, &values, 1)) {
					REX::WARN("UiHealthHud: the movie has no SetBars");
					return;
				}
				++applied;
				shown = count;
			}
		};

		RE::IMenu* Create(const RE::UIMessage&)
		{
			return new Panel();
		}

		void Message(RE::UI_MESSAGE_TYPE a_type)
		{
			if (const auto queue = RE::UIMessageQueue::GetSingleton()) {
				queue->AddMessage(NAME, a_type);
			}
		}

		// The menus the compass leaves its markers alone in, too.
		bool MenuUp()
		{
			using enum OpenMenus::Menu;
			return GameStop::Now() || OpenMenus::AnyOpen({ kDialogue, kPipboy, kWorkshop, kLooks, kPowerArmorMod });
		}

		// How far the head is above the feet; not a number without a skeleton.
		float HeadAboveFeet(RE::Actor* a_actor)
		{
			const auto head = Equipment::ChildNode(a_actor->Get3D(), HEAD_BONE);
			return head ? head->world.translate.z - a_actor->data.location.z : std::numeric_limits<float>::quiet_NaN();
		}

		// The friends whose stand-ins are drawn here.
		State Now(RE::PlayerCharacter* a_player, float a_seconds)
		{
			State state{ Party::LookNow(a_player), {} };
			for (const auto& info : RemotePlayers::List()) {
				if (!info.actor || !info.actor->Get3D() || info.actor->IsDisabled() || info.loading) {
					heights.erase(info.id);
					continue;
				}
				const float height = HealthBarRules::HeightOf(HeadAboveFeet(info.actor));
				const auto  was = heights.find(info.id);
				const float settled = was != heights.end() ? HealthBarRules::Settle(was->second, height, a_seconds) : height;
				heights[info.id] = settled;
				auto at = info.actor->data.location;
				at.z += settled;
				const auto screen = RE::HUDMenuUtils::WorldPtToScreenPt3(at);
				const auto look = HealthBarRules::LookOf(info.health, info.downed);
				std::string note;
				auto        filled = info.health;
				if (look == HealthBarRules::Look::kDown) {
					// The bar runs out with the time to reach them.
					const float since = std::chrono::duration<float>(Clock::now() - info.downedAt).count();
					const float whole = std::chrono::duration<float>(Downed::BleedOut()).count();
					const int   left = HealthBarRules::SecondsLeft(since, whole);
					// Past it they still wait for us, watching (WatchFriend).
					note = left > 0 ? Text::Format("party.bar_down", { { "n", left } }) : Text::Get("party.bar_waits");
					filled = left > 0 ? HealthBarRules::TimeLeft(since, whole) : std::uint8_t{ 100 };
				}
				state.bars.push_back({ info.id, info.name, std::move(note), filled, look,
					{ screen.x, screen.y, screen.z }, at.GetDistance(a_player->data.location), { at.x, at.y, at.z } });
			}
			return state;
		}
	}

	void Register()
	{
		if (const auto ui = RE::UI::GetSingleton()) {
			ui->RegisterMenu(NAME, &Create);
		}
	}

	void Frame()
	{
		if (noMovie || !Hud::IsSettled()) {
			return;
		}
		if (!Session::GetStatus().inWorld) {
			heights.clear();
			if (std::exchange(asked, false)) {
				Message(RE::UI_MESSAGE_TYPE::kHide);
			}
			return;
		}
		const auto  now = Clock::now();
		const float seconds = std::chrono::duration<float>(now - std::exchange(lastFrame, now)).count();
		const auto  player = RE::PlayerCharacter::GetSingleton();
		auto        state = Config::Get().healthBars && player && player->GetParentCell() && !MenuUp() ? Now(player, seconds) : State{};
		if (alive.load() == 0) {
			empty = true;
			// Made for the first friend seen, and kept for the session.
			if (!state.bars.empty() && now >= nextShow) {
				nextShow = now + SHOW_EVERY;
				asked = true;
				Message(RE::UI_MESSAGE_TYPE::kShow);
			}
			return;
		}
		if (std::exchange(empty, state.bars.empty()) && empty) {
			return;
		}
		described.clear();
		for (const auto& bar : state.bars) {
			described += std::format(" player{}={}%:{}:({:.3f},{:.3f},{:.3f}):{:.0f}", bar.id, bar.health, std::to_underlying(bar.look), bar.screen.x, bar.screen.y, bar.screen.z, bar.distance);
		}
		std::scoped_lock l{ stateLock };
		nextState = std::move(state);
	}

	std::string Describe()
	{
		return std::format("healthhud: on={} open={} applied={} shown={} noMovie={}{}", Config::Get().healthBars, alive.load() > 0, applied.load(), shown.load(), noMovie.load(), described);
	}
}

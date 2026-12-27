#include "game/Compass.h"

#include "game/RemotePlayers.h"
#include "Config.h"
#include "game/GameStop.h"
#include "game/HeightArrow.h"
#include "game/FriendMap.h"
#include "game/HookChain.h"
#include "game/Hud.h"
#include "game/UiPanel.h"
#include "game/MenuIcons.h"
#include "game/OpenMenus.h"
#include "game/Party.h"
#include "MainThread.h"
#include "Text.h"

namespace Compass
{
	void DrawPlayerMark(Scaleform::GFx::Value& a_graphics, std::uint32_t a_playerId, PingGestures::Level a_arrow);

	namespace
	{
		using GValue = Scaleform::GFx::Value;

		// The compass bar (the same HUDCompassWidget in both HUDs, see Surface) is 304 px across and shows about 100 degrees (N and E are 272 px apart).
		constexpr float PIXELS_PER_DEGREE = 3.02f;
		constexpr float HALF_WIDTH = 148.0f;  // past this they're pinned to the edge
		enum class Shape
		{
			kCircle,
			kSquare,
			kDiamond,
			kTriangle,
		};

		struct Marker
		{
			std::uint32_t    color;
			Shape            shape;
			std::string_view key;  // its name's text key, for the player list
		};

		constexpr std::array<Marker, 4> MARKERS{ {
			{ 0x4FC3F7, Shape::kCircle, "compass.blue_circle" },
			{ 0xFFB74D, Shape::kSquare, "compass.orange_square" },
			{ 0xF06292, Shape::kDiamond, "compass.pink_diamond" },
			{ 0xB39DDB, Shape::kTriangle, "compass.purple_triangle" },
		} };

		const Marker& MarkerOf(std::uint32_t a_playerId)
		{
			return MARKERS[a_playerId % MARKERS.size()];
		}

		// A marker on the compass: a friend (their shape) or a ping (a ring in the pinger's color), each player's own.
		struct Target
		{
			std::uint32_t id;       // the player: the friend, or who pinged
			bool          ping;
			float         x;        // on the compass
			bool          pinned;   // off to the side or behind: shown at the edge, dimmer
			PingGestures::Level arrow = PingGestures::Level::kSame;  // a friend's only
			bool                down = false;                        // ...theirs: red, and it pulses
			std::string         label;                               // ...their name and how far they are
		};

		// What each marker was last given (UI thread only): a value that has not changed is not written
		// again, so a HUD with nobody near shows no writes at all.
		struct Placed
		{
			float x = 0.0f;
			bool  visible = false;
			PingGestures::Level arrow = PingGestures::Level::kSame;
			bool        down = false;
			double      alpha = 0.0;
		};

		std::atomic<bool> inArmorHud{ false };  // the power armor HUD is up

		using AdvanceFn = void (*)(RE::IMenu*, float, std::uint64_t);

		// A compass the markers are drawn on, each in its own menu's movie, written from inside that menu's own update
		// (its AdvanceMovie, hooked). On foot it is the HUD's; in power armor the HUD's is hidden and PowerArmorHUDMenu
		// (PowerArmorHUDMenu.swf, a menu of its own) shows its compass, the same HUDCompassWidget with the same 304 px
		// bar, at its root: markers drawn only on the HUD's were missing in power armor. Both get them.
		struct Surface
		{
			const char* path;
			// Players we have made a marker for (UI thread only). The markers themselves are looked up by name every
			// time: loading a save rebuilds the HUD, maybe at the same address, and the power armor HUD is made anew
			// each time the player gets in; a kept reference would point at a destroyed object.
			std::set<std::uint64_t>         markerIds;
			std::map<std::uint64_t, Placed> placed;
			std::atomic<bool>               queued{ false };  // an update waits for its menu's next update
			std::atomic<std::uint32_t>      shown{ 0 };
			std::atomic<std::uint32_t>      advances{ 0 };
			AdvanceFn                       original = nullptr;
		};
		Surface hudCompass{ "root.BottomCenterGroup_mc.CompassWidget_mc" };
		Surface armorCompass{ "root.CompassWidget_mc" };

		// A marker's key in markerIds and placed: a friend's and a ping of theirs are two markers.
		std::uint64_t KeyOf(std::uint32_t a_playerId, bool a_ping)
		{
			return (static_cast<std::uint64_t>(a_ping) << 32) | a_playerId;
		}
		// While a loading screen is up (Hud::LoadingScreenUp) the HUD is being torn down or rebuilt; no
		// marker is touched until it has closed. Crashes in the HUD's render tree on loading screens
		// pointed here (TreeNode::SetVisible on the render thread, no plugin frame).
		std::atomic<std::uint32_t> skippedLoading{ 0 };
		// Nor while another menu is up (a conversation, the Pip-Boy, the workshop): the HUD hides and
		// rearranges itself then, and a host crashed in the HUD's render tree as a conversation opened,
		// with the markers being moved every frame by the dialogue camera turning the player.
		std::atomic<std::uint32_t> skippedMenus{ 0 };
		// Which threads the frame and the UI task ran on (distinct ids seen), for the crash reports.
		std::mutex                 threadsLock;
		std::set<std::thread::id>  frameThreads;
		std::set<std::thread::id>  uiThreads;

		void Seen(std::set<std::thread::id>& a_threads)
		{
			std::scoped_lock l{ threadsLock };
			a_threads.insert(std::this_thread::get_id());
		}

		// Menus during which the HUD is left alone. Asked of OpenMenus, never the UI: from the HUD's update,
		// which runs beside the main thread's drawing, a reference to a menu can decide which thread destroys
		// a closing one, and the workshop menu destroyed mid-draw deadlocks the game.
		bool OtherMenuOpen()
		{
			using enum OpenMenus::Menu;
			return GameStop::Now() || OpenMenus::AnyOpen({ kDialogue, kPipboy, kWorkshop, kLooks, kPowerArmorMod });
		}

		std::atomic<std::uint32_t> made{ 0 };

		float WrapDegrees(float a_degrees)
		{
			while (a_degrees > 180.0f) {
				a_degrees -= 360.0f;
			}
			while (a_degrees < -180.0f) {
				a_degrees += 360.0f;
			}
			return a_degrees;
		}

		bool Draw(GValue& a_graphics, const char* a_method, std::initializer_list<GValue> a_args)
		{
			return a_graphics.Invoke(a_method, nullptr, a_args.begin(), a_args.size());
		}

		// Each player slot gets its own shape as well as its own color.
		void DrawShape(GValue& a_graphics, Shape a_shape)
		{
			switch (a_shape) {
			case Shape::kCircle:
				Draw(a_graphics, "drawCircle", { GValue(0.0), GValue(0.0), GValue(6.0) });
				break;
			case Shape::kSquare:
				Draw(a_graphics, "drawRect", { GValue(-5.5), GValue(-5.5), GValue(11.0), GValue(11.0) });
				break;
			case Shape::kDiamond:
				Draw(a_graphics, "moveTo", { GValue(0.0), GValue(-7.5) });
				Draw(a_graphics, "lineTo", { GValue(6.5), GValue(0.0) });
				Draw(a_graphics, "lineTo", { GValue(0.0), GValue(7.5) });
				Draw(a_graphics, "lineTo", { GValue(-6.5), GValue(0.0) });
				Draw(a_graphics, "lineTo", { GValue(0.0), GValue(-7.5) });
				break;
			case Shape::kTriangle:
				Draw(a_graphics, "moveTo", { GValue(0.0), GValue(6.5) });
				Draw(a_graphics, "lineTo", { GValue(7.0), GValue(-6.0) });
				Draw(a_graphics, "lineTo", { GValue(-7.0), GValue(-6.0) });
				Draw(a_graphics, "lineTo", { GValue(0.0), GValue(6.5) });
				break;
			}
		}

		// The arrow over or under a friend's shape, clear of it and of a ping's ring round it (10 px), in the same line and
		// fill. The compass is 24 px above the bottom of the HUD's safe area, so the one below has room.
		void DrawArrow(GValue& a_graphics, PingGestures::Level a_arrow)
		{
			if (a_arrow == PingGestures::Level::kSame) {
				return;
			}
			const double side = a_arrow == PingGestures::Level::kAbove ? -1.0 : 1.0;  // y grows downwards
			Draw(a_graphics, "moveTo", { GValue(0.0), GValue(side * 18.0) });
			Draw(a_graphics, "lineTo", { GValue(5.0), GValue(side * 12.0) });
			Draw(a_graphics, "lineTo", { GValue(-5.0), GValue(side * 12.0) });
			Draw(a_graphics, "lineTo", { GValue(0.0), GValue(side * 18.0) });
		}

		constexpr std::uint32_t DOWN_COLOR = 0xFF3B30;
		constexpr double        SCALE = 1.5;     // a friend's shape, of the map's
		constexpr double        PINNED = 0.75;   // off to the side or behind
		constexpr double        LABEL_Y = -36.0; // the top of a friend's words, over their mark

		// A friend's mark on the compass: their shape in their color (red while they are down), large, with a white edge and a
		// black one round it, over whatever of the game's own is there; and an arrow at its side when they are above or below.
		void DrawFriend(GValue& a_mark, std::uint32_t a_playerId, PingGestures::Level a_arrow, bool a_down)
		{
			GValue shape, graphics;
			const GValue name{ "f4mpShape" };
			if (!a_mark.Invoke("getChildByName", &shape, &name, 1) || !shape.IsDisplayObject() || !shape.GetMember("graphics", &graphics)) {
				return;
			}
			const auto&  marker = MarkerOf(a_playerId);
			const GValue fill{ a_down ? DOWN_COLOR : marker.color };
			Draw(graphics, "clear", {});
			for (const bool edge : { true, false }) {  // the black edge under all of it first
				Draw(graphics, "lineStyle", { GValue(edge ? 4.0 : 1.4), GValue(edge ? 0x000000u : 0xFFFFFFu), GValue(1.0) });
				Draw(graphics, "beginFill", { fill, GValue(1.0) });
				DrawShape(graphics, marker.shape);
				if (a_arrow != PingGestures::Level::kSame) {
					const double side = a_arrow == PingGestures::Level::kAbove ? -1.0 : 1.0;  // y grows downwards
					Draw(graphics, "moveTo", { GValue(15.0), GValue(side * 6.0) });
					Draw(graphics, "lineTo", { GValue(20.0), GValue(side * -4.0) });
					Draw(graphics, "lineTo", { GValue(10.0), GValue(side * -4.0) });
					Draw(graphics, "lineTo", { GValue(15.0), GValue(side * 6.0) });
				}
				Draw(graphics, "endFill", {});
			}
		}

		// A friend's mark: a Sprite with their shape.
		std::optional<GValue> MakeFriend(Scaleform::GFx::Movie* a_movie)
		{
			GValue mark, shape;
			a_movie->CreateObject(&mark, "flash.display.Sprite");
			a_movie->CreateObject(&shape, "flash.display.Shape");
			if (!mark.IsDisplayObject() || !shape.IsDisplayObject()) {
				return std::nullopt;
			}
			mark.SetMember("mouseEnabled", GValue(false));
			mark.SetMember("mouseChildren", GValue(false));
			shape.SetMember("name", GValue("f4mpShape"));
			shape.SetMember("scaleX", GValue(SCALE));
			shape.SetMember("scaleY", GValue(SCALE));
			if (!mark.Invoke("addChild", nullptr, &shape, 1)) {
				return std::nullopt;
			}
			return mark;
		}

		std::string ChildName(std::uint64_t a_key)
		{
			return std::format("{}{}", (a_key >> 32) ? "f4mpPing" : "f4mpMarker", static_cast<std::uint32_t>(a_key));
		}

		// Where a friend's words go, as parts of the screen: over their mark, by our own menu (UiPingHud). On the game's HUD a
		// text of ours is drawn only where the game redraws, which over the bar is just up to its icons' tops.
		struct Told
		{
			std::vector<Label>                    labels;
			std::chrono::steady_clock::time_point at{};
		};
		std::mutex toldLock;
		Told       told;

		double Number(const GValue& a_object, const char* a_name, double a_default)
		{
			GValue value;
			return a_object.GetMember(a_name, &value) && value.IsNumber() ? value.GetNumber() : a_default;
		}

		// Whether the compass itself can be seen: the game fades or hides it, or the group it is in (a scope, a cutscene).
		bool Seen(const GValue& a_compass)
		{
			GValue at = a_compass;
			double alpha = 1.0;
			for (int i = 0; i < 4 && at.IsDisplayObject(); ++i) {
				GValue visible;
				if (at.GetMember("visible", &visible) && visible.IsBoolean() && !visible.GetBoolean()) {
					return false;
				}
				alpha *= Number(at, "alpha", 1.0);
				GValue parent;
				if (!at.GetMember("parent", &parent)) {
					break;
				}
				at = parent;
			}
			return alpha > 0.4;
		}

		void TellLabels(Scaleform::GFx::Movie* a_movie, GValue& a_compass, const std::vector<Target>& a_targets)
		{
			Told now;
			now.at = std::chrono::steady_clock::now();
			const auto frame = Hud::ScreenFrame(*a_movie);
			if (Seen(a_compass) && frame.x2 > frame.x1 && frame.y2 > frame.y1) {
				for (const auto& target : a_targets) {
					if (target.ping || target.label.empty()) {
						continue;
					}
					const GValue at[]{ GValue(static_cast<double>(target.x)), GValue(LABEL_Y) };
					GValue       point, spot;
					a_movie->CreateObject(&point, "flash.geom.Point", at, 2);
					if (!point.IsObject() || !a_compass.Invoke("localToGlobal", &spot, &point, 1) || !spot.IsObject()) {
						break;
					}
					now.labels.push_back({ static_cast<float>((Number(spot, "x", 0.0) - frame.x1) / (frame.x2 - frame.x1)),
						static_cast<float>((Number(spot, "y", 0.0) - frame.y1) / (frame.y2 - frame.y1)), target.down ? DOWN_COLOR : 0xFFFFFFu, target.label });
				}
			}
			std::scoped_lock l{ toldLock };
			told = std::move(now);
		}

		// The marker on the compass, if it's there.
		std::optional<GValue> FindShape(GValue& a_compass, std::uint64_t a_key)
		{
			const auto name = ChildName(a_key);
			GValue arg{ name.c_str() };
			GValue shape;
			if (!a_compass.Invoke("getChildByName", &shape, &arg, 1) || !shape.IsDisplayObject()) {
				return std::nullopt;
			}
			return shape;
		}

		// The marker, outlined in black so it stands out from the HUD, centered on (0, 0): a friend's shape filled in
		// their color, or a ping, a ring in the pinger's color round a dot (it fits round the pinger's own shape).
		std::optional<GValue> MakeShape(Scaleform::GFx::Movie* a_movie, GValue& a_compass, std::uint64_t a_key, const Target& a_target)
		{
			const auto& marker = MarkerOf(static_cast<std::uint32_t>(a_key));
			const auto  name = ChildName(a_key);
			if (!(a_key >> 32)) {
				auto mark = MakeFriend(a_movie);
				if (!mark) {
					return std::nullopt;
				}
				mark->SetMember("name", GValue(name.c_str()));
				DrawFriend(*mark, a_target.id, a_target.arrow, a_target.down);
				if (!a_compass.Invoke("addChild", nullptr, &*mark, 1)) {
					return std::nullopt;
				}
				++made;
				return mark;
			}
			GValue shape;
			a_movie->CreateObject(&shape, "flash.display.Shape");
			GValue graphics;
			if (!shape.IsDisplayObject() || !shape.GetMember("graphics", &graphics)) {
				return std::nullopt;
			}
			shape.SetMember("name", GValue(name.c_str()));
			{
				Draw(graphics, "lineStyle", { GValue(4.5), GValue(0x101010u), GValue(0.9) });
				Draw(graphics, "drawCircle", { GValue(0.0), GValue(0.0), GValue(10.0) });
				Draw(graphics, "lineStyle", { GValue(2.5), GValue(marker.color), GValue(1.0) });
				Draw(graphics, "drawCircle", { GValue(0.0), GValue(0.0), GValue(10.0) });
				Draw(graphics, "lineStyle", { GValue(1.0), GValue(0x101010u), GValue(0.9) });
				Draw(graphics, "beginFill", { GValue(marker.color), GValue(1.0) });
				Draw(graphics, "drawCircle", { GValue(0.0), GValue(0.0), GValue(3.0) });
				Draw(graphics, "endFill", {});
			}
			if (!a_compass.Invoke("addChild", nullptr, &shape, 1)) {
				return std::nullopt;
			}
			++made;
			return shape;
		}

		// Inside the menu's own update (HudAdvance, ArmorHudAdvance).
		void Apply(Surface& a_surface, RE::IMenu* a_hud, const std::vector<Target>& a_targets)
		{
			Seen(uiThreads);
			if (Hud::LoadingScreenUp()) {
				++skippedLoading;
				return;
			}
			if (OtherMenuOpen()) {
				++skippedMenus;
				return;
			}
			const auto movie = a_hud->uiMovie.get();
			GValue     compass;
			if (!movie || !movie->GetVariable(&compass, a_surface.path) || !compass.IsDisplayObject()) {
				return;
			}
			std::uint32_t visible = 0;
			for (const auto& target : a_targets) {
				const auto key = KeyOf(target.id, target.ping);
				auto       shape = FindShape(compass, key);
				if (!shape) {
					shape = MakeShape(movie, compass, key, target);
					if (!shape) {
						continue;
					}
					a_surface.markerIds.insert(key);
					a_surface.placed.erase(key);  // a fresh shape: everything below is written once
					auto& fresh = a_surface.placed[key];
					fresh.arrow = target.arrow;
					fresh.down = target.down;
					shape->SetMember("y", GValue(0.0));
				}
				auto& was = a_surface.placed[key];
				if (was.arrow != target.arrow || was.down != target.down) {
					DrawFriend(*shape, target.id, target.arrow, target.down);
					was.arrow = target.arrow;
					was.down = target.down;
				}
				if (was.x != target.x) {
					shape->SetMember("x", GValue(static_cast<double>(target.x)));
					was.x = target.x;
				}
				// A downed friend's never dims at the edge: it pulses wherever they are.
				const double alpha = target.down   ? CompassGuide::Pulse(std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count()) :
				                     target.pinned ? (target.ping ? 0.5 : PINNED) :
				                                     1.0;
				if (!was.visible || was.alpha != alpha) {
					shape->SetMember("alpha", GValue(alpha));
					was.alpha = alpha;
				}
				if (!was.visible) {
					shape->SetMember("visible", GValue(true));
					was.visible = true;
				}
				++visible;
			}
			for (const auto id : a_surface.markerIds) {
				if (std::ranges::none_of(a_targets, [&](const Target& a_target) { return KeyOf(a_target.id, a_target.ping) == id; })) {
					auto& was = a_surface.placed[id];
					if (!was.visible) {
						continue;
					}
					if (auto shape = FindShape(compass, id)) {
						shape->SetMember("visible", GValue(false));
					}
					was.visible = false;
				}
			}
			a_surface.shown = visible;
			// In power armor the HUD's own compass is hidden, and the armor's tells them.
			if (&a_surface == &armorCompass || !inArmorHud) {
				TellLabels(movie, compass, a_targets);
			}
		}

		// The markers are written from inside the HUD menu's own AdvanceMovie, after the engine's update of
		// it: F4SE's UI tasks (and our frame task, before the game work moved to the main thread) run on the
		// game's job threads while the engine advances menus in a job of its own and the main thread draws
		// them, and marker writes from there were behind the crashes in Scaleform's render tree (loads, a
		// conversation opening). In the HUD's own update nothing else touches the HUD movie. The plugin posts
		// no UI task at all any more (a test reads the source).
		constexpr std::size_t ADVANCE_MOVIE_INDEX = 0x04;  // IMenu::AdvanceMovie
		std::atomic<std::uintptr_t> hookedHudVtable{ 0 };
		std::atomic<bool>           hookedArmorHud{ false };
		std::mutex                  targetsLock;
		std::vector<Target>         latestTargets;  // from the frame task, for the next HUD update
		Stopped                     armorStopped;   // main thread

		// After the menu's own update: the update queued for this compass, if any. One queued before a load (or its
		// loading screen) names a HUD that is being torn down and rebuilt; it is dropped, and Frame queues a fresh one
		// once the HUD has settled.
		void Update(Surface& a_surface, RE::IMenu* a_menu)
		{
			if (Hud::LoadingScreenUp() || !Hud::IsSettled()) {
				a_surface.queued = false;
				return;
			}
			if (!a_surface.queued.exchange(false)) {
				return;
			}
			std::vector<Target> targets;
			{
				std::scoped_lock l{ targetsLock };
				targets = latestTargets;
			}
			Apply(a_surface, a_menu, targets);
		}

		void HudAdvance(RE::IMenu* a_this, float a_timeDelta, std::uint64_t a_time)
		{
			hudCompass.original(a_this, a_timeDelta, a_time);
			++hudCompass.advances;
			if (Hud::LoadingScreenUp() || !Hud::IsSettled()) {
				hudCompass.queued = false;
				return;
			}
			Hud::OnHudAdvance(a_this, !OtherMenuOpen());
			UiPanel::OnHudAdvance(a_this);
			// The icons over friends in a menu (MenuIcons), queued by their own frame.
			MenuIcons::OnHudAdvance(a_this);
			Update(hudCompass, a_this);
		}

		// The power armor HUD's update: only the markers on its compass.
		void ArmorHudAdvance(RE::IMenu* a_this, float a_timeDelta, std::uint64_t a_time)
		{
			armorCompass.original(a_this, a_timeDelta, a_time);
			++armorCompass.advances;
			Update(armorCompass, a_this);
		}

		// The power armor HUD is made each time the player gets in and let go when they get out, so it is not looked
		// up (OpenMenus): its class's update is hooked in its vtable, found by the address library, once.
		void HookArmorHud()
		{
			if (hookedArmorHud.exchange(true)) {
				return;
			}
			MainThread::Assert("Compass::HookArmorHud");
			const auto vtable = RE::VTABLE::PowerArmorHUDMenu[0].address();
			const auto slot = vtable + sizeof(void*) * ADVANCE_MOVIE_INDEX;
			HookChain::Note(HookChain::AtSlot(*reinterpret_cast<const std::uintptr_t*>(slot), 0), "Compass: the power armor HUD's update");
			armorCompass.original = *reinterpret_cast<AdvanceFn*>(slot);
			REL::WriteSafeData(slot, reinterpret_cast<std::uintptr_t>(&ArmorHudAdvance));
			REX::INFO("Compass: hooked the power armor HUD's update (vtable {:X})", vtable);
		}

		void HookHud()
		{
			if (hookedHudVtable != 0) {
				return;  // one HUD class; never patched twice, and the HUD isn't looked up again
			}
			// The plugin's one menu lookup (see OpenMenus): on the main thread, between frames, and for the HUD, which
			// the UI keeps for the whole game; the reference is let go before anything is drawn.
			MainThread::Assert("Compass::HookHud");
			const auto ui = RE::UI::GetSingleton();
			const auto menu = ui ? ui->GetMenu("HUDMenu") : nullptr;
			if (!menu) {
				return;
			}
			const auto vtable = *reinterpret_cast<std::uintptr_t*>(menu.get());
			const auto slot = vtable + sizeof(void*) * ADVANCE_MOVIE_INDEX;
			HookChain::Note(HookChain::AtSlot(*reinterpret_cast<const std::uintptr_t*>(slot), 0), "Compass: the HUD's update");
			hudCompass.original = *reinterpret_cast<AdvanceFn*>(slot);
			REL::WriteSafeData(slot, reinterpret_cast<std::uintptr_t>(&HudAdvance));
			hookedHudVtable = vtable;
			REX::INFO("Compass: hooked the HUD's update (vtable {:X})", vtable);
		}

		std::map<std::uint32_t, PingGestures::Level> arrows;  // what each friend's arrow last said (main thread)

		// A place as a player's state names it: the interior, or the worldspace outside.
		std::pair<std::uint32_t, std::uint32_t> PlaceOf(const RE::TESObjectCELL& a_cell)
		{
			return a_cell.IsInterior() ? std::pair{ a_cell.GetFormID(), 0u } :
			                             std::pair{ 0u, a_cell.worldSpace ? a_cell.worldSpace->GetFormID() : 0u };
		}

		std::vector<Target> FindTargets()
		{
			std::vector<Target> targets;
			const auto friends = RemotePlayers::List();
			std::erase_if(arrows, [&](const auto& a_entry) {
				return std::ranges::none_of(friends, [&](const auto& a_info) { return a_info.id == a_entry.first; });
			});
			const auto player = RE::PlayerCharacter::GetSingleton();
			const auto cell = player ? player->GetParentCell() : nullptr;
			if (!cell) {
				return targets;
			}
			const auto here = PlaceOf(*cell);
			const auto& position = player->data.location;
			// The way the camera looks, which the game's own compass shows: in third person it turns round a player who stands
			// still, and marks placed by the body's heading stayed behind.
			const auto  look = Party::LookNow(player).direction;
			const float heading = (std::hypot(look.x, look.y) > 0.01f ? std::atan2(look.x, look.y) : player->data.angle.z) * 180.0f / std::numbers::pi_v<float>;
			const auto  add = [&](std::uint32_t a_id, bool a_ping, float a_x, float a_y, PingGestures::Level a_arrow = PingGestures::Level::kSame, bool a_down = false, const std::string& a_label = {}) {
				const float dx = a_x - position.x;
				const float dy = a_y - position.y;
				if (dx * dx + dy * dy < 1.0f) {
					if (!a_ping) {
						targets.push_back({ a_id, a_ping, 0.0f, false, a_arrow, a_down, a_label });  // straight above or below: no way to turn to
					}
					return;
				}
				const float bearing = std::atan2(dx, dy) * 180.0f / std::numbers::pi_v<float>;
				const float x = WrapDegrees(bearing - heading) * PIXELS_PER_DEGREE;
				targets.push_back({ a_id, a_ping, std::clamp(x, -HALF_WIDTH, HALF_WIDTH), std::abs(x) > HALF_WIDTH, a_arrow, a_down, a_label });
			};
			for (const auto& info : friends) {
				if (!info.state) {
					continue;
				}
				const auto& state = *info.state;
				const auto  way = FriendMap::WayTo(state);
				if (!way) {
					continue;
				}
				const auto  x = static_cast<float>(way->at.x);
				const auto  y = static_cast<float>(way->at.y);
				const bool  them = way->where == CompassGuide::Where::kHere;
				const float dz = them ? state.z - position.z : 0.0f;
				const float units = std::sqrt((x - position.x) * (x - position.x) + (y - position.y) * (y - position.y) + dz * dz);
				add(info.id, false, x, y, them ? FriendArrow(info.id, state.cell, state.worldspace, state.z) : PingGestures::Level::kSame, info.downed,
					Text::Format(CompassGuide::TextKey(way->where, info.downed), { { "name", info.name }, { "m", CompassGuide::Metres(units) } }));
			}
			// Pings (our own too) in our cell or worldspace, in the pinger's color (Party, PingRules::LIFETIME).
			for (const auto& ping : Party::PingMarkers()) {
				if (std::pair{ ping.cell, ping.worldspace } == here) {
					add(ping.pinger, true, ping.x, ping.y);
				}
			}
			return targets;
		}
	}

	void Frame()
	{
		if (!Hud::LoadingScreenUp()) {
			HookHud();  // the HUD messages go out through it too, markers or not
			HookArmorHud();
		}
		if (!Config::Get().compassMarkers || Hud::LoadingScreenUp() || !Hud::IsSettled()) {
			return;  // the HUD is being torn down or rebuilt (loading screen, or a game load just finished)
		}
		Seen(frameThreads);
		// Out of power armor its HUD is gone and shows nothing: its count of markers is set so (Stopped).
		const bool noArmorHud = armorStopped.Frame(hudCompass.advances.load(), armorCompass.advances.load());
		inArmorHud = !noArmorHud && armorCompass.advances.load() != 0;
		if (noArmorHud) {
			armorCompass.shown = 0;
		}
		if (OtherMenuOpen()) {
			++skippedMenus;
			return;  // the markers stay where they were until the menu has closed
		}
		auto targets = FindTargets();
		if (targets.empty() && hudCompass.shown.load() == 0 && armorCompass.shown.load() == 0) {
			return;  // nobody to show and nothing showing: the HUD is not touched at all (main menu, loads, playing alone)
		}
		{
			std::scoped_lock l{ targetsLock };
			latestTargets = std::move(targets);
		}
		hudCompass.queued = true;
		armorCompass.queued = true;
	}

	std::string MarkerName(std::uint32_t a_playerId)
	{
		return Text::Get(MarkerOf(a_playerId).key);
	}

	std::uint32_t MarkerColor(std::uint32_t a_playerId)
	{
		return MarkerOf(a_playerId).color;
	}

	int MarkerShape(std::uint32_t a_playerId)
	{
		return static_cast<int>(MarkerOf(a_playerId).shape);
	}

	PingGestures::Level FriendArrow(std::uint32_t a_playerId, std::uint32_t a_cell, std::uint32_t a_worldspace, float a_z)
	{
		MainThread::Assert("Compass::FriendArrow");
		const auto player = RE::PlayerCharacter::GetSingleton();
		const auto cell = player ? player->GetParentCell() : nullptr;
		const bool together = cell && PlaceOf(*cell) == std::pair{ a_cell, a_worldspace };
		auto&      arrow = arrows[a_playerId];
		arrow = PingGestures::LevelOf(arrow, HeightArrow::Above(together, together ? player->data.location.z : 0.0f, a_z));
		return arrow;
	}

	// A friend's mark afresh: their shape filled in their color, outlined in black, with its arrow. FriendMap draws the
	// ones on the Pip-Boy's maps with it (declared there, not in Compass.h: see FriendMap.cpp).
	void DrawPlayerMark(Scaleform::GFx::Value& a_graphics, std::uint32_t a_playerId, PingGestures::Level a_arrow)
	{
		const auto& marker = MarkerOf(a_playerId);
		Draw(a_graphics, "clear", {});
		Draw(a_graphics, "lineStyle", { GValue(1.5), GValue(0x101010u), GValue(0.9) });
		Draw(a_graphics, "beginFill", { GValue(marker.color), GValue(1.0) });
		DrawShape(a_graphics, marker.shape);
		DrawArrow(a_graphics, a_arrow);
		Draw(a_graphics, "endFill", {});
	}

	std::vector<Label> Labels()
	{
		std::scoped_lock l{ toldLock };
		// From the HUD's last update: with it stopped (a menu, a load), nobody's.
		return std::chrono::steady_clock::now() - told.at < std::chrono::milliseconds(250) ? told.labels : std::vector<Label>{};
	}

	std::string Describe()
	{
		std::scoped_lock l{ threadsLock };
		return std::format("compass: shown={} made={} skippedLoading={} skippedMenus={} frameThreads={} hudThreads={} hudAdvances={} armorShown={} armorAdvances={}",
			hudCompass.shown.load(), made.load(), skippedLoading.load(), skippedMenus.load(), frameThreads.size(), uiThreads.size(), hudCompass.advances.load(),
			armorCompass.shown.load(), armorCompass.advances.load());
	}
}

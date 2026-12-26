#include "game/WatchFriend.h"

#include "Text.h"
#include "game/Equipment.h"
#include "game/HookChain.h"
#include "game/Hud.h"
#include "game/RemotePlayers.h"
#include "game/WatchView.h"

namespace WatchFriend
{
	namespace
	{
		using Clock = std::chrono::steady_clock;

		constexpr const char* HEAD_BONE = "Head";
		constexpr std::size_t CAMERA_UPDATE = 0x03;  // TESCamera's
		constexpr std::size_t STATE_UPDATE = 0x0B;   // TESCameraState's
		constexpr auto        AGAIN = std::chrono::seconds{ 20 };  // the player is told again who they wait for

		using CameraUpdateFn = void (*)(RE::TESCamera*);
		using StateUpdateFn = void (*)(RE::TESCameraState*, RE::BSTSmartPointer<RE::TESCameraState>&);

		CameraUpdateFn originalCameraUpdate = nullptr;
		StateUpdateFn  originalStateUpdate = nullptr;
		bool           hooked = false;

		// Where the hooks put the camera; the lock as the camera may be asked off the main thread.
		std::mutex                       viewLock;
		std::optional<WatchView::View>   view;
		std::atomic<std::uint32_t>       byCamera{ 0 };  // each hook's calls, for the dev channel
		std::atomic<std::uint32_t>       byState{ 0 };

		std::uint32_t                    watched = 0;  // the friend, 0 for none
		std::optional<WatchView::View>   follows;      // their head and look, as followed so far (the view is in front of it)
		Clock::time_point                lastFrame{};
		std::optional<Clock::time_point> toldAt;
		bool                             toldFar = false;

		std::optional<WatchView::View> ViewNow()
		{
			const std::scoped_lock lock{ viewLock };
			return view;
		}

		// The camera's root set to the view, with the camera under it. Only in the bleed-out state: the get-up's transition and
		// every other view are the game's own.
		void Place(RE::TESCamera* a_camera)
		{
			const auto now = ViewNow();
			const auto camera = RE::PlayerCamera::GetSingleton();
			const auto root = camera && a_camera == camera ? camera->cameraRoot.get() : nullptr;
			if (!now || !root || camera->currentState.get() != camera->cameraStates[RE::CameraStates::kBleedout].get()) {
				return;
			}
			const auto axes = WatchView::AxesOf(now->heading, now->pitch);
			auto&      local = root->local;
			for (std::size_t row = 0; row < 3; ++row) {
				local.rotate.entry[row] = { axes[row].x, axes[row].y, axes[row].z, 0.0f };
			}
			local.translate = { now->at.x, now->at.y, now->at.z };
			RE::NiUpdateData update{};
			root->Update(update);
		}

		void CameraUpdateHook(RE::TESCamera* a_this)
		{
			originalCameraUpdate(a_this);
			byCamera.fetch_add(1, std::memory_order_relaxed);
			Place(a_this);
		}

		void StateUpdateHook(RE::TESCameraState* a_this, RE::BSTSmartPointer<RE::TESCameraState>& a_next)
		{
			originalStateUpdate(a_this, a_next);
			byState.fetch_add(1, std::memory_order_relaxed);
			Place(a_this->camera);
		}

		template <class T>
		void HookSlot(void* a_object, std::size_t a_index, T a_hook, T& a_original, const char* a_name)
		{
			const auto slot = *reinterpret_cast<std::uintptr_t*>(a_object) + sizeof(void*) * a_index;
			HookChain::Note(HookChain::AtSlot(*reinterpret_cast<const std::uintptr_t*>(slot), 0), a_name);
			a_original = *reinterpret_cast<T*>(slot);
			REL::WriteSafeData(slot, reinterpret_cast<std::uintptr_t>(a_hook));
		}

		void Hook()
		{
			const auto camera = RE::PlayerCamera::GetSingleton();
			const auto state = camera ? camera->cameraStates[RE::CameraStates::kBleedout].get() : nullptr;
			if (hooked || !state) {
				return;
			}
			hooked = true;
			HookSlot(static_cast<RE::TESCamera*>(camera), CAMERA_UPDATE, &CameraUpdateHook, originalCameraUpdate, "WatchFriend: the player camera's Update");
			HookSlot(state, STATE_UPDATE, &StateUpdateHook, originalStateUpdate, "WatchFriend: the bleed-out camera's Update");
			REX::INFO("WatchFriend: hooked the player camera's and the bleed-out camera's updates");
		}

		void Show(std::optional<WatchView::View> a_view)
		{
			const std::scoped_lock lock{ viewLock };
			view = a_view;
		}

		RE::NiAVObject* HeadOf(const RemotePlayers::Info& a_info)
		{
			return a_info.actor && !a_info.loading && !a_info.actor->IsDisabled() ? Equipment::ChildNode(a_info.actor->Get3D(), HEAD_BONE) : nullptr;
		}
	}

	void Frame(bool a_watch)
	{
		const auto  now = Clock::now();
		const float seconds = std::chrono::duration<float>(now - std::exchange(lastFrame, now)).count();
		if (!a_watch) {
			if (watched != 0 || toldAt) {
				Show(std::nullopt);
				watched = 0;
				follows.reset();
				toldAt.reset();
				REX::INFO("WatchFriend: over; the camera is our own again");
			}
			return;
		}
		Hook();
		// Who we watch, kept while they are on their feet and can be seen; else the first who is and can.
		const auto                 friends = RemotePlayers::List();
		const RemotePlayers::Info* seen = nullptr;
		const RemotePlayers::Info* any = nullptr;
		for (const auto& info : friends) {
			if (info.downed || info.health == 0) {
				continue;
			}
			any = any ? any : &info;
			if (HeadOf(info) && (!seen || info.id == watched)) {
				seen = &info;
			}
		}
		const auto name = [](const RemotePlayers::Info* a_info) { return a_info && !a_info->name.empty() ? a_info->name : Text::Get("party.a_friend"); };
		if (seen) {
			const auto&           head = HeadOf(*seen)->world.translate;
			const float           heading = seen->actor->data.angle.z;
			const float           pitch = seen->state ? static_cast<float>(seen->state->pitch) * 0.01745329252f : 0.0f;
			WatchView::View       to{ { head.x, head.y, head.z }, heading, pitch };
			if (seen->id == watched && follows) {
				to = WatchView::Follow(*follows, to, seconds);
			}
			follows = to;
			to.at = WatchView::Eyes(to.at, to.heading);
			Show(to);
			if (watched != seen->id) {
				REX::INFO("WatchFriend: looking out of player {}'s eyes until they help us up", seen->id);
				watched = seen->id;
			}
			Place(RE::PlayerCamera::GetSingleton());  // the picture's camera, whichever of the updates comes last
		} else {
			follows.reset();
			Show(std::nullopt);  // too far off for our game to have them: our own body
			watched = 0;
		}
		const bool far = !seen;
		if (any && (!toldAt || now - *toldAt >= AGAIN || far != toldFar)) {
			toldAt = now;
			toldFar = far;
			Hud::Notify(Text::Format(far ? "down.watching_far" : "down.watching", { { "player", name(seen ? seen : any) } }));
		}
	}

	std::string Describe()
	{
		const auto now = ViewNow();
		return std::format("watch: friend={} hooked={} calls={}/{} view={}", watched, hooked, byCamera.load(std::memory_order_relaxed), byState.load(std::memory_order_relaxed),
			now ? std::format("{:.0f},{:.0f},{:.0f} heading {:.2f} pitch {:.2f}", now->at.x, now->at.y, now->at.z, now->heading, now->pitch) : "own");
	}
}

// Copyright (c) 2026 Skitzelles - part of COOP Fallout, a fork of F4Multiplayer (github.com/Jolley71717/F4Multiplayer).
// GPL-3.0-or-later with the Modding and Linking exceptions; see LICENSE and EXCEPTIONS.

#include "game/Kit.h"

#include "game/Hud.h"
#include "game/Story.h"
#include "game/WorldSync.h"

namespace Kit
{
	namespace
	{
		using Clock = std::chrono::steady_clock;
		using UserFlag = RE::UserEvents::USER_EVENT_FLAG;
		using OtherFlag = RE::OtherInputEvents::OTHER_EVENT_FLAG;

		constexpr std::uint32_t PIPBOY = 0x00021B3B;
		constexpr auto          CHECK_INTERVAL = 3s;
		constexpr auto          LOCKED_FOR = 20s;  // controls locked this long with nothing going on: left over, not a scene

		// What a player can't do without: fight, open the Pip-Boy, use VATS and favourites.
		constexpr std::uint32_t NEEDED_USER = static_cast<std::uint32_t>(UserFlag::kMenu) | static_cast<std::uint32_t>(UserFlag::kFighting) |
											  static_cast<std::uint32_t>(UserFlag::kMainFour) | static_cast<std::uint32_t>(UserFlag::kVATS);
		constexpr std::uint32_t ALL_USER = 0x0FFF;
		constexpr std::uint32_t ALL_OTHER = 0x07FF;

		Clock::time_point                nextCheck{};
		std::optional<Clock::time_point> lockedSince;
		std::uint32_t                    repairs = 0;

		std::uint32_t PipboyCount(RE::PlayerCharacter* a_player)
		{
			std::uint32_t count = 0;
			if (const auto item = RE::TESForm::GetFormByID(PIPBOY)) {
				a_player->GetItemCount(count, item, false);
			}
			return count;
		}

		// Controls switched off by any layer. (A layer holds what it allows: all bits set = it locks
		// nothing; a control works only while every layer allows it.)
		std::uint32_t LockedUser()
		{
			const auto    manager = RE::BSInputEnableManager::GetSingleton();
			std::uint32_t allowed = ALL_USER;
			if (manager) {
				RE::BSAutoLock l{ manager->layerLock };
				for (const auto& layer : manager->layers) {
					allowed &= layer.inputUserEvents.underlying();
				}
			}
			return ~allowed & ALL_USER;
		}

		// Nothing is going on that would explain locked controls.
		bool Idle(RE::PlayerCharacter* a_player)
		{
			const auto ui = RE::UI::GetSingleton();
			return ui && ui->menuMode == 0 && !a_player->GetCurrentScene() && static_cast<int>(a_player->DoGetSitSleepState()) == 0 && !a_player->IsDead(false);
		}

		int UnlockLayers()
		{
			const auto manager = RE::BSInputEnableManager::GetSingleton();
			if (!manager) {
				return 0;
			}
			std::vector<std::uint32_t> ids;
			{
				RE::BSAutoLock l{ manager->layerLock };
				for (std::uint32_t i = 0; i < manager->layers.size(); ++i) {
					if ((manager->layers[i].inputUserEvents.underlying() & ALL_USER) != ALL_USER || (manager->layers[i].otherInputEvents.underlying() & ALL_OTHER) != ALL_OTHER) {
						ids.push_back(i);
					}
				}
			}
			for (const auto id : ids) {
				manager->EnableUserEvent(id, static_cast<UserFlag>(ALL_USER), true, RE::UserEvents::SENDER_ID::kScript);
				manager->EnableOtherEvent(id, static_cast<OtherFlag>(ALL_OTHER), true, RE::UserEvents::SENDER_ID::kScript);
			}
			return static_cast<int>(ids.size());
		}
	}

	std::string Repair()
	{
		const auto player = RE::PlayerCharacter::GetSingleton();
		if (!player || !WorldSync::InWorld()) {
			return "not in the world";
		}
		const bool addPipboy = PipboyCount(player) == 0;
		if (addPipboy) {
			RE::Console::ExecuteCommand(std::format("player.additem {:X} 1", PIPBOY).c_str());
		}
		// (Worn again either way: a Pip-Boy that is carried but not worn doesn't open.)
		RE::Console::ExecuteCommand(std::format("player.equipitem {:X} 1", PIPBOY).c_str());
		const int layers = UnlockLayers();
		++repairs;
		lockedSince.reset();
		const auto done = std::format("Pip-Boy {}, {} set(s) of locked controls released", addPipboy ? "added" : "already there", layers);
		REX::INFO("Kit: repaired: {}", done);
		return done;
	}

	void Frame()
	{
		const auto now = Clock::now();
		if (now < nextCheck) {
			return;
		}
		nextCheck = now + CHECK_INTERVAL;
		const auto player = RE::PlayerCharacter::GetSingleton();
		if (!player || !WorldSync::InWorld() || Story::InOpening() || !Idle(player)) {
			lockedSince.reset();
			return;
		}
		const bool noPipboy = PipboyCount(player) == 0;
		const bool locked = (LockedUser() & NEEDED_USER) != 0;
		if (!noPipboy && !locked) {
			lockedSince.reset();
			return;
		}
		if (!lockedSince) {
			lockedSince = now;
		}
		// No Pip-Boy out in the world is never right. Locked controls can be a scripted moment: only
		// when they stay locked with nothing going on.
		if (noPipboy || now - *lockedSince >= LOCKED_FOR) {
			Repair();
			Hud::Notify(noPipboy ? "Multiplayer: your character had no Pip-Boy - added, and controls unlocked" : "Multiplayer: your controls were locked - unlocked");
		}
	}

	std::string LockForTest()
	{
		const auto manager = RE::BSInputEnableManager::GetSingleton();
		if (!manager) {
			return "error: no input manager";
		}
		// What the opening leaves behind on a character pulled out of it: a layer of its own that
		// allows no fighting and no menus.
		static RE::BSTSmartPointer<RE::BSInputEnableLayer> layer;
		if (!layer && !manager->AllocateNewLayer(layer, "F4MP test lock")) {
			return "error: no free layer";
		}
		manager->EnableUserEvent(layer->layerID, static_cast<UserFlag>(NEEDED_USER), false, RE::UserEvents::SENDER_ID::kScript);
		return Describe();
	}

	std::string Describe()
	{
		const auto player = RE::PlayerCharacter::GetSingleton();
		const auto manager = RE::BSInputEnableManager::GetSingleton();
		std::string out = std::format("kit: pipboy={} repairs={} opening={} lockedUser={:03X} layers:", player ? PipboyCount(player) : 0, repairs, Story::InOpening(), LockedUser());
		if (manager) {
			RE::BSAutoLock l{ manager->layerLock };
			// Only the layers that lock something (allowed bits shown).
			for (std::uint32_t i = 0; i < manager->layers.size(); ++i) {
				const auto&         layer = manager->layers[i];
				const std::uint32_t user = layer.inputUserEvents.underlying() & ALL_USER;
				const std::uint32_t other = layer.otherInputEvents.underlying() & ALL_OTHER;
				if (user != ALL_USER || other != ALL_OTHER) {
					const char* name = i < manager->debugNames.size() ? manager->debugNames[i].c_str() : "";
					out += std::format(" [{} '{}' user={:03X} other={:03X}]", i, name ? name : "", user, other);
				}
			}
			out += std::format(" of {}", manager->layers.size());
		}
		return out;
	}
}

#include "game/Stimpaks.h"

#include "Text.h"
#include "game/ConsoleQueue.h"
#include "game/Downed.h"
#include "game/Hud.h"
#include "game/RemotePlayers.h"

#include <chrono>
#include <format>
#include <utility>

namespace Stimpaks
{
	namespace
	{
		using Clock = std::chrono::steady_clock;

		constexpr std::uint32_t STIMPAK = 0x00023736;            // Fallout4.esm
		constexpr auto          AGAIN = std::chrono::seconds(2);  // their health shows the last one only after a moment

		std::vector<Protocol::Revive> outgoing;
		Clock::time_point             lastUse{};

		RE::PlayerCharacter* Player()
		{
			const auto player = RE::PlayerCharacter::GetSingleton();
			return player && player->GetParentCell() ? player : nullptr;
		}

		std::uint32_t CountOf(RE::PlayerCharacter* a_player)
		{
			std::uint32_t count = 0;
			if (const auto item = RE::TESForm::GetFormByID<RE::TESBoundObject>(STIMPAK)) {
				a_player->GetItemCount(count, item, false);
			}
			return count;
		}

		std::string NameOf(std::uint32_t a_player)
		{
			auto name = RemotePlayers::NameOf(a_player);
			return name.empty() ? Text::Get("together.someone") : name;
		}
	}

	std::uint32_t Carried()
	{
		const auto player = Player();
		return player ? CountOf(player) : 0;
	}

	bool Helps(std::uint32_t a_friend)
	{
		if (a_friend == 0 || Carried() == 0) {
			return false;
		}
		for (const auto& info : RemotePlayers::List()) {
			if (info.id == a_friend) {
				return !info.downed && !info.loading && info.health > 0 && info.health < 100;
			}
		}
		return false;
	}

	void UseOn(std::uint32_t a_friend)
	{
		const auto player = Player();
		const auto now = Clock::now();
		// Asked again as it is used: the menu was open meanwhile.
		if (!player || Downed::IsDown() || player->IsDead(false) || !Helps(a_friend) || now - lastUse < AGAIN) {
			Hud::Notify(Text::Get("together.not_now"));
			return;
		}
		const auto item = RE::TESForm::GetFormByID<RE::TESBoundObject>(STIMPAK);
		const auto before = CountOf(player);
		RE::TESObjectREFR::RemoveItemData data{ item, 1 };
		player->RemoveItem(data);
		if (CountOf(player) + 1 != before) {
			REX::WARN("Stimpaks: ours would not leave our player ({} before, {} now); none used", before, CountOf(player));
			Hud::Notify(Text::Get("together.not_now"));
			return;
		}
		lastUse = now;
		outgoing.push_back({ a_friend });
		REX::INFO("Stimpaks: one of ours used on player {}, {} left", a_friend, before - 1);
		Hud::Notify(Text::Format("stimpak.used", { { "player", NameOf(a_friend) } }));
	}

	void Hear(const Protocol::Revive& a_from)
	{
		const auto player = Player();
		if (!player || Downed::IsDown() || player->IsDead(false) || !RemotePlayers::Has(a_from.playerId)) {
			return;
		}
		// Given and used at once: its effects are the game's. The command's extra arguments must stay out: with "0 1" the game
		// leaves the Stimpak unused in the inventory (seen in game).
		ConsoleQueue::Run(std::format("player.additem {:08X} 1 1", STIMPAK));
		ConsoleQueue::Run(std::format("player.equipitem {:08X}", STIMPAK));
		REX::INFO("Stimpaks: player {} used one on us", a_from.playerId);
		Hud::Notify(Text::Format("stimpak.got", { { "player", NameOf(a_from.playerId) } }));
	}

	std::vector<Protocol::Revive> TakeOutgoing() { return std::exchange(outgoing, {}); }

	void Reset()
	{
		outgoing.clear();
		lastUse = {};
	}
}

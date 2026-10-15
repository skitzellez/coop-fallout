// Copyright (c) 2026 Skitzelles - part of COOP Fallout, a fork of F4Multiplayer (github.com/Jolley71717/F4Multiplayer).
// GPL-3.0-or-later with the Modding and Linking exceptions; see LICENSE and EXCEPTIONS.

#include "game/Rules.h"

#include "Config.h"
#include "game/Hud.h"

namespace Rules
{
	namespace
	{
		using Clock = std::chrono::steady_clock;

		constexpr auto         CHECK_INTERVAL = 1s;
		constexpr auto         REPEAT_INTERVAL = 10s;  // the host says it again this often, changed or not
		constexpr std::uint8_t SURVIVAL = 5;           // RE::DifficultyLevel::kSurvival and above
		constexpr auto         DIFFICULTY_SETTING = "iDifficulty:GamePlay"sv;

		std::optional<Protocol::Rules>         hosts;  // what the host said; empty = our own settings count
		std::optional<Protocol::Rules>         sent;
		Clock::time_point                      nextCheck{};
		Clock::time_point                      nextRepeat{};
		std::vector<std::vector<std::uint8_t>> outgoing;
		bool                                   survivalWarned = false;
		std::uint32_t                          difficultySets = 0;
		std::uint32_t                          difficultyFailures = 0;

		std::optional<std::uint8_t> LocalDifficulty()
		{
			const auto player = RE::PlayerCharacter::GetSingleton();
			if (!player) {
				return std::nullopt;
			}
			return static_cast<std::uint8_t>(std::clamp(static_cast<int>(player->GetDifficultyLevel()), 0, 6));
		}

		const char* DifficultyName(std::uint8_t a_level)
		{
			static constexpr std::array names{ "Very Easy", "Easy", "Normal", "Hard", "Very Hard", "Survival", "Survival" };
			return names[(std::min)(static_cast<std::size_t>(a_level), names.size() - 1)];
		}

		bool Same(const Protocol::Rules& a_left, const Protocol::Rules& a_right)
		{
			return a_left.difficulty == a_right.difficulty && a_left.xpShare == a_right.xpShare && a_left.revive == a_right.revive;
		}

		// Host: what this game plays by is what everyone plays by.
		void Report(Clock::time_point a_now)
		{
			const auto difficulty = LocalDifficulty();
			if (!difficulty) {
				return;
			}
			const auto&           settings = Config::Get();
			const Protocol::Rules now{ *difficulty, settings.xpShare, settings.revive };
			if (sent && Same(*sent, now) && a_now < nextRepeat) {
				return;
			}
			if (sent && sent->difficulty != now.difficulty) {
				Hud::Notify(std::format("Multiplayer: difficulty is now {} for everyone", DifficultyName(now.difficulty)));
			}
			sent = now;
			nextRepeat = a_now + REPEAT_INTERVAL;
			outgoing.push_back(Protocol::Encode(now, Protocol::MessageType::kReportRules));
		}

		// Everyone else: stay on the host's difficulty, also after changing it in our own menu.
		void Follow()
		{
			const auto difficulty = LocalDifficulty();
			if (!hosts || !difficulty || *difficulty == hosts->difficulty) {
				return;
			}
			// Survival changes the character for good (saving, fast travel, needs): never switched
			// into or out of from here.
			if (*difficulty >= SURVIVAL || hosts->difficulty >= SURVIVAL) {
				if (!survivalWarned) {
					survivalWarned = true;
					Hud::Notify(std::format("Multiplayer: the host plays on {}, you on {}. Survival can't be matched automatically.", DifficultyName(hosts->difficulty),
						DifficultyName(*difficulty)));
				}
				return;
			}
			if (SetDifficulty(hosts->difficulty) && LocalDifficulty() == hosts->difficulty) {
				++difficultySets;
				Hud::Notify(std::format("Multiplayer: difficulty set to {} (the host's setting)", DifficultyName(hosts->difficulty)));
			} else if (++difficultyFailures == 1) {
				Hud::Notify(std::format("Multiplayer: the host plays on {}. Set your difficulty to match.", DifficultyName(hosts->difficulty)));
			}
		}
	}

	void Frame(bool a_inSession)
	{
		const auto now = Clock::now();
		if (!a_inSession || now < nextCheck) {
			return;
		}
		nextCheck = now + CHECK_INTERVAL;
		if (Config::Get().host) {
			Report(now);
		} else {
			Follow();
		}
	}

	std::vector<std::vector<std::uint8_t>> TakeOutgoing()
	{
		return std::exchange(outgoing, {});
	}

	void Apply(const Protocol::Rules& a_rules)
	{
		if (Config::Get().host) {
			return;
		}
		if (!hosts || !Same(*hosts, a_rules)) {
			REX::INFO("Rules: the host's settings: difficulty {} ({}), kill XP share {:.0f}%, revive {}", a_rules.difficulty, DifficultyName(a_rules.difficulty),
				a_rules.xpShare * 100.0f, a_rules.revive);
			survivalWarned = false;
			difficultyFailures = 0;
		}
		hosts = a_rules;
		nextCheck = {};
	}

	void Reset()
	{
		hosts.reset();
		sent.reset();
		survivalWarned = false;
		difficultyFailures = 0;
	}

	float XpShare()
	{
		return hosts ? hosts->xpShare : Config::Get().xpShare;
	}

	bool Revive()
	{
		return hosts ? hosts->revive : Config::Get().revive;
	}

	bool SetDifficulty(std::uint8_t a_level)
	{
		const auto setting = RE::GetINISetting(DIFFICULTY_SETTING);
		if (!setting || a_level >= SURVIVAL) {
			return false;
		}
		setting->SetInt(a_level);
		return true;
	}

	std::string Describe()
	{
		const auto difficulty = LocalDifficulty();
		const auto setting = RE::GetINISetting(DIFFICULTY_SETTING);
		return std::format("rules: {} difficulty={} setting={} xpShare={:.2f} revive={} hostDifficulty={} sets={} failures={}", Config::Get().host ? "host" : hosts ? "following" : "own",
			difficulty ? static_cast<int>(*difficulty) : -1, setting ? setting->GetInt() : -1, XpShare(), Revive(), hosts ? static_cast<int>(hosts->difficulty) : -1, difficultySets,
			difficultyFailures);
	}
}

#pragma once

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string_view>

// A dog for the player whose friend has Dogmeat already. A companion has one owner, so a second player's "come along" to
// Dogmeat is refused; that player gets a dog of their own instead: Dogmeat's record placed anew, so all he can be told and
// taught works on it, in a silver coat, so nobody takes one for the other. It is that player's for good (their save keeps
// it), friends' games see it by the rule for companions made at run time (MadeCompanions.h), and each game puts the coat on
// by itself: every dog of Dogmeat's record made at run time wears it.
//
// The rules, game-free, for the tests.
namespace SecondDogRules
{
	inline constexpr std::uint32_t DOGMEAT = 0x01D162;       // the dog himself, a reference of Fallout4.esm
	inline constexpr std::uint32_t DOGMEAT_BASE = 0x01D15C;  // his record

	// Whether the actor is a second dog: of Dogmeat's record, made at run time.
	[[nodiscard]] constexpr bool Is(std::uint32_t a_ref, std::uint32_t a_base)
	{
		return a_base == DOGMEAT_BASE && (a_ref >> 24) == 0xFF;
	}

	// The coat: for each of his materials that shows fur, ours (dist/data/Materials/Actors/COOP). His eyes stay.
	struct Swap
	{
		std::string_view theirs;
		std::string_view ours;
	};
	inline constexpr std::array COAT{
		Swap{ "actors\\Dogmeat\\DogmeatBody.BGSM", "actors\\COOP\\SilverBody.BGSM" },
		Swap{ "actors\\Dogmeat\\DogmeatBodyFur.BGSM", "actors\\COOP\\SilverBodyFur.BGSM" },
		Swap{ "actors\\Dogmeat\\DogmeatHead.BGSM", "actors\\COOP\\SilverHead.BGSM" },
		Swap{ "actors\\Dogmeat\\DogmeatHeadFur.BGSM", "actors\\COOP\\SilverHeadFur.BGSM" },
	};

	// Whether a shape's material is one the coat takes the place of, whatever folder its name begins with and its case.
	[[nodiscard]] constexpr bool Wears(std::string_view a_material)
	{
		const auto low = [](char a_c) { return a_c >= 'A' && a_c <= 'Z' ? static_cast<char>(a_c + 32) : a_c == '/' ? '\\' : a_c; };
		return std::ranges::any_of(COAT, [&](const Swap& a_swap) {
			return a_material.size() >= a_swap.theirs.size() &&
			       std::ranges::equal(a_material.substr(a_material.size() - a_swap.theirs.size()), a_swap.theirs, {}, low, low);
		});
	}

	// The dog our player talks to. Dogmeat's talk is a scene of DogmeatQuest, whose actor is the quest's "dogmeat" alias and
	// not the dog that was pressed: whichever dog our player looks at is put there, else the one that walks with them; with
	// neither it stays. a_aimed: Dogmeat or our own second dog under the crosshair (0 none); a_slot: who walks with us.
	inline constexpr std::uint32_t DOGMEAT_QUEST = 0x06DFAF;
	inline constexpr std::uint32_t DOGMEAT_ALIAS = 0;

	[[nodiscard]] constexpr std::uint32_t TalksTo(std::uint32_t a_aimed, std::uint32_t a_slot, std::uint32_t a_now)
	{
		return a_aimed != 0 ? a_aimed : a_slot != 0 ? a_slot : a_now;
	}

	// The talk's "come along" recruits Dogmeat by his own id, whichever dog was asked: whether the second dog takes his
	// place in the slot. a_theirs: Dogmeat is a friend's, and the refusal of our recruit sees to it (Companions).
	[[nodiscard]] constexpr bool WrongDog(std::uint32_t a_slot, bool a_secondAsked, bool a_theirs)
	{
		return a_slot == DOGMEAT && a_secondAsked && !a_theirs;
	}

	// Whether a dog the game says is with our player (CurrentCompanionFaction) is. Dogmeat's record is a unique NPC's, so
	// the engine writes that faction into the record and not on the dog: with one of them in our slot, every dog of the
	// record reads as our companion, our copy of a friend's among them. Taken for ours it was never mirrored: it ran its
	// own AI by our player, and fought, while the friend's own dog was with them (in a game, 2026-12-26).
	// a_friends: the session's book has it as a friend's companion. a_slot: the dog in our slot, 0 for none or not read
	// yet: the game's word stands then for Dogmeat himself, not for a dog made at run time, which may be a friend's.
	[[nodiscard]] constexpr bool WithUs(std::uint32_t a_ref, bool a_friends, std::uint32_t a_slot)
	{
		return !a_friends && (a_slot == a_ref || (a_slot == 0 && a_ref == DOGMEAT));
	}

	// The gift: asked for as our recruit of Dogmeat is refused, made once he is out of our slot and nobody else is in it.
	class Gift
	{
	public:
		using Clock = std::chrono::steady_clock;
		static constexpr auto SETTLE = std::chrono::seconds(2);  // the dismissal's scripts run a few frames after its call
		static constexpr auto LAST = std::chrono::seconds(60);

		void Ask(Clock::time_point a_now)
		{
			if (!asked) {
				asked = true;
				since = a_now;
				freeSince = {};
			}
		}
		[[nodiscard]] bool Asked() const { return asked; }
		void               Drop() { asked = false; }

		// Whether to give it now. a_free: our companions' slots are empty and our player can be given one (in no
		// conversation, not down). Said once: true ends the asking.
		[[nodiscard]] bool Due(Clock::time_point a_now, bool a_free)
		{
			if (!asked) {
				return false;
			}
			if (a_now - since > LAST) {
				asked = false;
				return false;
			}
			if (!a_free) {
				freeSince = {};
				return false;
			}
			if (freeSince == Clock::time_point{}) {
				freeSince = a_now;
			}
			if (a_now - freeSince < SETTLE) {
				return false;
			}
			asked = false;
			return true;
		}

	private:
		bool              asked = false;
		Clock::time_point since{};
		Clock::time_point freeSince{};
	};
}

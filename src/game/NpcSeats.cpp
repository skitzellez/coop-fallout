#include "game/NpcSeats.h"

#include <format>
#include <unordered_map>

#include "game/Equipment.h"
#include "game/MoveSync.h"
#include "game/Puppets.h"
#include "game/Seats.h"
#include "game/WorldSync.h"

namespace NpcSeats
{
	namespace
	{
		using PlayTime = ArmorFrames::PlayTime;

		struct Told
		{
			std::uint32_t           owner = 0;
			Protocol::Seat          seat;
			std::uint8_t            spot = Protocol::ActorSeat::NO_SPOT;
			RE::ObjectRefHandle     ours;           // our copy of it, once found
			PlayTime                lookAt{};       // none found: looked for again then
			std::uint32_t           actor = 0;      // the copy the tries are for
			int                     tries = 0;
			PlayTime                triedAt{};
			std::optional<PlayTime> readySince;     // that copy has had its 3D and AI process since
			bool                    held = false;   // held by us for it (Puppets::Hold)
			bool                    logged = false;
		};
		std::unordered_map<std::uint32_t, Told> told;

		std::uint32_t heard = 0, entered = 0, missed = 0, left = 0;

		void LetGo(Told& a_told, RE::Actor* a_actor)
		{
			if (std::exchange(a_told.held, false)) {
				Puppets::Hold(a_actor, false);
			}
		}

		RE::NiPointer<RE::TESObjectREFR> Find(Told& a_told, const RE::Actor* a_actor, PlayTime a_played)
		{
			if (const auto kept = a_told.ours.get(); kept && Seats::Usable(kept.get(), a_actor)) {
				return kept;
			}
			a_told.ours = {};
			if (a_played < a_told.lookAt) {
				return {};
			}
			a_told.lookAt = a_played + std::chrono::seconds(1);
			const auto found = Seats::Find(a_told.seat, a_actor);
			if (found) {
				a_told.ours = found->GetHandle();
			}
			return found;
		}
	}

	Protocol::ActorSeat Of(std::uint32_t a_id, RE::Actor* a_actor)
	{
		Protocol::ActorSeat out{ .refId = a_id };
		if (a_actor->IsDead(false)) {
			return out;
		}
		// A creature in its hole is AmbushShare's; a person's seat only.
		// Nor one the engine only says it sits in: a save can load with its body elsewhere (Sheffield, asleep in his place and
		// in a chair 1871 units off at once).
		if (const auto in = Puppets::FurnitureOf(a_actor); !in || WorldSync::IsAmbushFurniture(in.get()) || a_actor->data.location.GetDistance(in->data.location) > StandInSeat::NEAR) {
			return out;
		}
		auto own = Seats::OwnOf(a_actor, Equipment::InPowerArmor(a_actor));
		own.work = false;  // tried too: made for NPCs, where a stand-in (a player's body) never took to it
		using enum StandInSeat::SitState;
		const auto state = static_cast<StandInSeat::SitState>(own.sitState);
		if (state == kWantToSit || state == kWantToSleep) {
			return out;
		}
		if (const auto seat = StandInSeat::Tell(own)) {
			out.seat = *seat;
			const auto spot = a_actor->currentProcess->middleHigh->occupiedFurnitureMarkerID;
			out.spot = spot < Protocol::ActorSeat::NO_SPOT ? static_cast<std::uint8_t>(spot) : Protocol::ActorSeat::NO_SPOT;
		}
		return out;
	}

	void Heard(const Protocol::ActorSeat& a_seat, std::uint32_t a_owner)
	{
		++heard;
		auto& entry = told[a_seat.refId];
		if (entry.owner != a_owner || !(entry.seat == a_seat.seat) || entry.spot != a_seat.spot) {
			// Its copy is stood up, or put in the other seat, by the next Update.
			entry.owner = a_owner;
			entry.seat = a_seat.seat;
			entry.spot = a_seat.spot;
			entry.ours = {};
			entry.lookAt = {};
			entry.tries = 0;
			entry.logged = false;
		}
	}

	void Update(std::uint32_t a_id, std::uint32_t a_owner, RE::Actor* a_actor, const RE::NiPoint3& a_spot, bool a_up, PlayTime a_played)
	{
		// One never told of is in none there; ours may be in one of our own save's.
		auto& entry = told[a_id];
		if (entry.actor != a_actor->GetFormID()) {
			entry.actor = a_actor->GetFormID();
			entry.tries = 0;
			entry.held = false;
			entry.logged = false;
			entry.readySince.reset();
		}
		const auto process = a_actor->currentProcess;
		const bool there = a_actor->Get3D() && process && process->middleHigh && !a_actor->IsDisabled() && !a_actor->IsDead(false);
		if (!there) {
			entry.readySince.reset();
			LetGo(entry, a_actor);
			return;
		}
		if (!entry.readySince) {
			entry.readySince = a_played;
		}

		const bool wanted = a_up && entry.owner == a_owner && entry.seat.base != 0;
		const auto in = Puppets::FurnitureOf(a_actor);
		const auto target = wanted && !StandInSeat::NeverSeats(entry.seat.base) ? Find(entry, a_actor, a_played) : RE::NiPointer<RE::TESObjectREFR>{};

		StandInSeat::Facts facts;
		facts.wanted = wanted;
		facts.found = static_cast<bool>(target);
		facts.near = target && a_spot.GetDistance(target->data.location) <= StandInSeat::NEAR;
		facts.ready = a_played - *entry.readySince >= StandInSeat::READY_AFTER;
		facts.inArmor = Equipment::InPowerArmor(a_actor);
		facts.tries = entry.tries;
		facts.sinceTried = a_played - entry.triedAt;
		// One that was on its own way to it as we took it over has it for its seat already, with its body anywhere (Sheffield,
		// 1871 units from his chair, stood there for as long as his owner's sat): out of it, then in at once.
		const auto state = static_cast<StandInSeat::SitState>(a_actor->DoGetSitSleepState());
		const bool walking = (state == StandInSeat::SitState::kWantToSit || state == StandInSeat::SitState::kWantToSleep) && (entry.tries == 0 || facts.sinceTried >= StandInSeat::ENTRY_WAIT);
		facts.inTarget = in && target && in.get() == target.get() && !walking && a_actor->data.location.GetDistance(target->data.location) <= StandInSeat::NEAR;

		facts.inOther = in && !facts.inTarget && !in->As<RE::Actor>();

		// Unlike a stand-in, a copy with no seat to go to here, or none that would take it, goes on following its owner's.
		const bool hopeless = wanted && !facts.inTarget && !facts.inOther && (!facts.found || !facts.ready || StandInSeat::Spent(facts));
		if (facts.found && StandInSeat::Spent(facts) && !facts.inTarget && !entry.logged) {
			entry.logged = true;
			if (MoveSync::Loggable(++missed)) {
				REX::INFO("NpcSeats: our copy {:08X} of {:08X} did not get into furniture {:08X} (base {:08X}) in {} tries (sit state {}); it follows its owner's, standing ({} so far)",
					a_actor->GetFormID(), a_id, target->GetFormID(), entry.seat.base, entry.tries, static_cast<int>(a_actor->DoGetSitSleepState()), missed);
			}
		}
		switch (hopeless ? StandInSeat::Act::kFollow : StandInSeat::Choose(facts)) {
		case StandInSeat::Act::kFollow:
			LetGo(entry, a_actor);
			break;
		case StandInSeat::Act::kStand:
			// Only what we put or kept in a seat: an idle its own game left it in is ReleaseIdle's, once its owner walks.
			if (entry.held || wanted || a_actor->data.location.GetDistance(a_spot) > StandInSeat::NEAR) {
				Puppets::StandUp(a_actor);
				entry.held = false;
				entry.logged = false;
				++left;
			}
			break;
		case StandInSeat::Act::kEnter:
			{
				const auto way = StandInSeat::SnapNext(entry.tries) ? Puppets::Entry::kSnap : Puppets::Entry::kActivate;
				++entry.tries;
				entry.triedAt = a_played;
				// The very place its owner's has first; the engine's own pick is the first free one.
				if (entry.tries != 1 || entry.spot == Protocol::ActorSeat::NO_SPOT || !Puppets::PutIn(a_actor, target.get(), entry.spot)) {
					Puppets::Enter(a_actor, target.get(), way);
				}
				Puppets::Hold(a_actor, true);
				entry.held = true;
				break;
			}
		case StandInSeat::Act::kHold:
			if (!Puppets::IsHeld(a_actor)) {
				Puppets::Hold(a_actor, true);
			}
			entry.held = true;
			if (facts.inTarget && !entry.logged) {
				entry.logged = true;
				if (MoveSync::Loggable(++entered)) {
					REX::INFO("NpcSeats: our copy {:08X} of {:08X} is in furniture {:08X} (base {:08X}) as its owner's is, after {} tries (sit state {}; {} so far)", a_actor->GetFormID(), a_id,
						target->GetFormID(), entry.seat.base, entry.tries, static_cast<int>(a_actor->DoGetSitSleepState()), entered);
				}
			}
			break;
		}
	}

	void Forget(std::uint32_t a_id)
	{
		told.erase(a_id);
	}

	void Reset()
	{
		told.clear();
	}

	std::string Describe()
	{
		return std::format("npcSeats: known={} heard={} entered={} missed={} left={}", told.size(), heard, entered, missed, left);
	}

	std::string Describe(std::uint32_t a_id)
	{
		const auto it = told.find(a_id);
		if (it == told.end()) {
			return "seat told: never";
		}
		const auto& entry = it->second;
		return std::format("seat told: ref={:08X} base={:08X} spot={} by {} tries={} held={}", entry.seat.ref, entry.seat.base, entry.spot, entry.owner, entry.tries, entry.held);
	}
}

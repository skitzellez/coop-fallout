#include "game/TroubleMark.h"

#include "BugReport.h"
#include "Log.h"
#include "game/ActivateWatch.h"
#include "game/ConsoleQueue.h"
#include "game/GameStop.h"
#include "game/GraphInfo.h"
#include "game/NpcSync.h"
#include "game/OpenMenus.h"
#include "game/Puppets.h"
#include "game/RemotePlayers.h"
#include "game/SaveGuard.h"
#include "game/TroublePicture.h"
#include "game/TroubleRules.h"
#include "game/WorkshopSync.h"
#include "net/FriendReports.h"
#include "net/Session.h"

#include <chrono>
#include <thread>

namespace TroubleMark
{
	namespace
	{
		using TroubleRules::Clock;

		constexpr float       AROUND = 2500.0f;   // units (36 m): the NPCs a mark names
		constexpr std::size_t MOST_NPCS = 12;     // the nearest of them
		constexpr float       WATCHED = 5000.0f;  // units: further off the engine itself lets an NPC stand and walk (the edge of what is loaded)
		constexpr auto        LOOK_EVERY = std::chrono::seconds{ 1 };
		constexpr float       BENCH_NEAR = 12000.0f;

		TroubleRules::Walkers  walkers;
		TroubleRules::Stutters stutters;
		// Our own NPCs set going again (Unstick), until what came of it is known.
		struct Sent
		{
			RE::NiPoint3      from;
			Clock::time_point at{};
		};
		std::unordered_map<std::uint32_t, Sent>              sent;
		std::unordered_map<std::uint32_t, Clock::time_point> detailed;  // when the log last had all of an NPC's
		std::uint32_t          unstuck = 0, stayedStuck = 0;
		constexpr auto         UNSTICK_WAIT = std::chrono::seconds{ 10 };
		Clock::time_point      nextLook{};
		Clock::time_point      nextPress{};
		std::uint32_t          marks = 0, walkersTold = 0, stuttersTold = 0;

		struct Near
		{
			RE::NiPointer<RE::Actor> actor;
			float                    away = 0;
		};

		std::vector<Near> ActorsWithin(float a_reach)
		{
			std::vector<Near> out;
			const auto        player = RE::PlayerCharacter::GetSingleton();
			const auto        lists = RE::ProcessLists::GetSingleton();
			if (!player || !lists) {
				return out;
			}
			for (const auto& handle : lists->highActorHandles) {
				const auto actor = handle.get();
				if (actor && actor.get() != player && actor->Get3D() && !actor->IsDisabled()) {
					if (const auto away = actor->data.location.GetDistance(player->data.location); away <= a_reach) {
						out.push_back({ actor, away });
					}
				}
			}
			std::ranges::sort(out, {}, &Near::away);
			return out;
		}

		float SpeedOf(const RE::Actor& a_actor)
		{
			// What its legs walk at: the animation's own speed, 0 standing. Its body's velocity reads 0 for a copy that is moved for
			// its owner, and in most frames of a walk of our own.
			static const RE::BSFixedString SPEED{ "Speed" };
			const RE::IAnimationGraphManagerHolder* graph = &a_actor;
			float                          speed = 0.0f;
			return graph->GetGraphVariableImplFloat(SPEED, speed) ? speed : 0.0f;
		}

		std::string LineOf(RE::Actor& a_actor, float a_away)
		{
			const auto  base = a_actor.GetObjectReference();
			const auto  name = a_actor.GetDisplayFullName();
			const auto& at = a_actor.data.location;
			const auto  process = a_actor.currentProcess;
			const auto  package = process ? process->currentPackage.package : nullptr;
			// A friend's character goes by no name: players in logs are numbers.
			const bool  friends = Puppets::IsPuppet(&a_actor) && !NpcSync::Owner(a_actor.GetFormID());
			return std::format("{:08X} '{}' (base {:08X}) {:.0f} away at ({:.0f},{:.0f},{:.0f}): run by {}, speed {:.0f}, seat {}, package {:08X}, dead {}, in combat {}", a_actor.GetFormID(),
				friends ? "a player" : name ? name : "", base ? base->GetFormID() : 0, a_away, at.x, at.y, at.z, NpcSync::Owner(a_actor.GetFormID()), SpeedOf(a_actor),
				static_cast<std::int32_t>(a_actor.DoGetSitSleepState()), package ? package->GetFormID() : 0, a_actor.IsDead(false), a_actor.IsInCombat());
		}

		// What the way ahead of an NPC meets, at its shins, its hips and its head: the engine's own pick through the cell's physics
		// (TESObjectCELL::Pick, +4CAB60), past the NPC's own body, which the rays start in.
		std::string AheadOf(RE::Actor& a_actor)
		{
			constexpr float REACH = 160.0f;
			constexpr int   PASSED = 6;
			const auto      cell = a_actor.GetParentCell();
			if (!cell) {
				return "no cell";
			}
			using ObjectFn = RE::NiAVObject*(RE::bhkPickData*, const RE::hknpCollisionResult*);
			static REL::Relocation<ObjectFn> objectOf{ RE::ID::bhkPickData::GetNiAVObject };
			const auto&                      at = a_actor.data.location;
			const float                      heading = a_actor.data.angle.z;
			std::string                      out;
			for (const float height : { 20.0f, 60.0f, 105.0f }) {
				const RE::NiPoint3 from{ at.x, at.y, at.z + height };
				const RE::NiPoint3 way{ std::sin(heading), std::cos(heading), 0.0f };
				float              along = 0.0f;
				std::string        met = "clear";
				for (int i = 0; i < PASSED && along < REACH; ++i) {
					RE::bhkPickData pick;
					pick.SetStartEnd(from + way * along, from + way * REACH);
					static_cast<void>(cell->Pick(pick));
					if (pick.pickFailed || !pick.HasHit()) {
						met = pick.pickFailed ? "not known" : met;
						break;
					}
					const float fraction = pick.GetHitFraction();
					if (!std::isfinite(fraction)) {
						break;
					}
					along += std::clamp(fraction, 0.0f, 1.0f) * (REACH - along);
					const auto object = objectOf(&pick, &pick.result);
					const auto ref = object ? RE::TESObjectREFR::FindReferenceFor3D(object) : nullptr;
					if (ref != &a_actor) {
						const auto base = ref ? ref->GetObjectReference() : nullptr;
						met = std::format("{:08X} (base {:08X}, layer {}) at {:.0f}", ref ? ref->GetFormID() : 0, base ? base->GetFormID() : 0,
							static_cast<std::uint32_t>(pick.result.hitBodyInfo.shapeCollisionFilterInfo.val().GetCollisionLayer()), along);
						break;
					}
					along += 2.0f;
				}
				out += std::format("{}{:.0f} up: {}", out.empty() ? "" : "; ", height, met);
			}
			return out;
		}

		// Who stands by an NPC, each where it is from it (ahead, to its right), and what its own body is doing.
		std::string AroundOf(RE::Actor& a_actor)
		{
			constexpr float BY = 200.0f;
			const auto&     at = a_actor.data.location;
			const float     heading = a_actor.data.angle.z;
			const auto      player = RE::PlayerCharacter::GetSingleton();
			std::string     out = std::format("heading {:.0f}, ahead: {}; by it:", heading * 57.29578f, AheadOf(a_actor));
			const auto      tell = [&](RE::Actor& a_one) {
                const auto dx = a_one.data.location.x - at.x;
                const auto dy = a_one.data.location.y - at.y;
                const auto name = a_one.GetDisplayFullName();
                const bool friends = &a_one == player || (Puppets::IsPuppet(&a_one) && !NpcSync::Owner(a_one.GetFormID()));
                out += std::format(" {:08X} '{}' {:.0f} ahead {:.0f} right {:.0f} up, run by {}{}, speed {:.0f};", a_one.GetFormID(), friends ? "a player" : name ? name : "",
						 dx * std::sin(heading) + dy * std::cos(heading), dx * std::cos(heading) - dy * std::sin(heading), a_one.data.location.z - at.z, NpcSync::Owner(a_one.GetFormID()),
						 Puppets::IsPuppet(&a_one) ? " (a copy)" : "", SpeedOf(a_one));
			};
			if (player && player->data.location.GetDistance(at) <= BY) {
				tell(*player);
			}
			for (const auto& [other, away] : ActorsWithin(WATCHED)) {
				if (other.get() != &a_actor && other->data.location.GetDistance(at) <= BY) {
					tell(*other);
				}
			}
			const auto process = a_actor.currentProcess;
			if (const auto body = process && process->middleHigh ? process->middleHigh->charController.get() : nullptr) {
				out += std::format(" its body: flags={:08X} wants={} speedPct={:.2f} bumped={} bumpedCharacter={} supported={} radius={:.2f}", body->flags, static_cast<int>(body->wantState.underlying()),
					body->speedPct, static_cast<bool>(body->bumpedBody), static_cast<bool>(body->bumpedCharCollisionObject), body->supportCount, body->radius);
			}
			return out;
		}

		// An NPC our game runs that walks on one spot picks its package, and so its way, again, as the console's evp has it do. Not in
		// a fight or a scene, whose own steps move it, nor a friend's (it walks as its own game says, where this is done).
		void Unstick(RE::Actor& a_actor, Clock::time_point a_now)
		{
			const auto runner = NpcSync::Owner(a_actor.GetFormID());
			if ((runner != 0 && runner != Session::LocalId()) || Puppets::IsPuppet(&a_actor) || a_actor.IsInCombat() || a_actor.GetCurrentScene()) {
				return;
			}
			sent[a_actor.GetFormID()] = { a_actor.data.location, a_now };
			ConsoleQueue::Run(std::format("{:08X}.evp", a_actor.GetFormID()));
		}

		void LookAtSent(Clock::time_point a_now)
		{
			std::erase_if(sent, [&](const auto& a_entry) {
				if (a_now - a_entry.second.at < UNSTICK_WAIT) {
					return false;
				}
				if (const auto actor = SaveGuard::LookUp<RE::Actor>(a_entry.first)) {
					const auto went = actor->data.location.GetDistance(a_entry.second.from);
					const bool going = went > TroubleRules::GETS_NOWHERE || SpeedOf(*actor) < TroubleRules::WALKS;
					++(going ? unstuck : stayedStuck);
					REX::INFO("Trouble: {:08X}, made to look for its way again, {} ({:.0f} units on; {} so far got going, {} not)", a_entry.first, going ? "got going" : "is still on the spot", went,
						unstuck, stayedStuck);
				}
				return true;
			});
		}

		std::string Stamp()
		{
			const auto now = std::chrono::floor<std::chrono::milliseconds>(std::chrono::system_clock::now());
			auto       text = std::format("{:%F_%H-%M-%S}", std::chrono::zoned_time{ std::chrono::current_zone(), now });
			std::ranges::replace(text, '.', '-');
			return text;
		}

		// On a thread of its own: the window answers from the game's, and the file takes a moment.
		void TakePicture()
		{
			const auto folder = Log::Path().parent_path();
			if (folder.empty()) {
				return;
			}
			const auto name = std::format("{}{}{}", TroubleRules::PICTURE_PREFIX, Stamp(), TroubleRules::PICTURE_SUFFIX);
			try {
				std::thread{ [folder, name] {
					try {
						if (const auto why = TroublePicture::Save(folder / name); !why.empty()) {
							REX::WARN("Trouble mark: no picture: {}", why);
							return;
						}
						REX::INFO("Trouble mark: the picture is {}", name);
						std::vector<std::string> names;
						std::error_code          ec;
						for (const auto& file : std::filesystem::directory_iterator{ folder, ec }) {
							const auto text = file.path().filename().u8string();
							names.emplace_back(text.begin(), text.end());
						}
						for (const auto& gone : TroubleRules::PicturesToRemove(std::move(names))) {
							std::filesystem::remove(folder / gone, ec);
						}
					} catch (const std::exception& e) {
						REX::WARN("Trouble mark: no picture: {}", e.what());
					}
				} }.detach();
			} catch (const std::exception& e) {
				REX::WARN("Trouble mark: no picture: {}", e.what());
			}
		}

		// The workbench nearest to our player.
		RE::TESObjectREFR* BenchNear(const RE::PlayerCharacter& a_player)
		{
			RE::TESObjectREFR* best = nullptr;
			float              least = BENCH_NEAR;
			for (const auto id : WorkshopSync::KnownBenches()) {
				const auto bench = SaveGuard::LookUp<RE::TESObjectREFR>(id);
				if (bench && bench->GetParentCell()) {
					if (const auto away = bench->data.location.GetDistance(a_player.data.location); away < least) {
						least = away;
						best = bench;
					}
				}
			}
			return best;
		}
	}

	void Snapshot(std::string_view a_who)
	{
		++marks;
		const auto player = RE::PlayerCharacter::GetSingleton();
		const auto cell = player ? player->GetParentCell() : nullptr;
		REX::INFO("Trouble mark ({}): ==== our game at this moment ====", a_who);
		if (!player || !cell) {
			REX::INFO("Trouble mark: not in the world");
			TakePicture();
			return;
		}
		const auto& at = player->data.location;
		const auto  place = player->currentLocation;
		REX::INFO("Trouble mark: we are at ({:.0f},{:.0f},{:.0f}) heading {:.0f} in cell {:08X} ({}), '{}'; life state {}, seat {}, menus stop the game {}", at.x, at.y, at.z,
			player->data.angle.z * 57.29578f, cell->GetFormID(), cell->IsInterior() ? "inside" : "outside", place && place->GetFullName() ? place->GetFullName() : "",
			static_cast<std::int32_t>(static_cast<RE::ActorState&>(*player).lifeState), static_cast<std::int32_t>(player->DoGetSitSleepState()), GameStop::Now());
		REX::INFO("Trouble mark: session: {}player {}, {}; {}", Session::LocalId() ? "" : "none; ", Session::LocalId(), Session::GetStatus().hosting ? "hosting" : "not hosting", NpcSync::Describe());
		for (const auto& info : RemotePlayers::List()) {
			if (info.state) {
				REX::INFO("Trouble mark: player {} is at ({:.0f},{:.0f},{:.0f}), {:.0f} from us, health {}%, down {}, loading {}", info.id, info.state->x, info.state->y, info.state->z,
					std::hypot(info.state->x - at.x, info.state->y - at.y, info.state->z - at.z), info.health, info.downed, info.loading);
			} else {
				REX::INFO("Trouble mark: player {} is somewhere our game lacks, or loading {}", info.id, info.loading);
			}
		}
		if (const auto target = ActivateWatch::CrosshairTarget(); target && *target) {
			const auto ref = target->get();
			const auto base = ref->GetObjectReference();
			const auto actor = ref->As<RE::Actor>();
			const auto name = actor && Puppets::IsPuppet(actor) && !NpcSync::Owner(ref->GetFormID()) ? "a player" : ref->GetDisplayFullName();
			REX::INFO("Trouble mark: looking at {:08X} '{}' (base {:08X}): {}", ref->GetFormID(), name ? name : "", base ? base->GetFormID() : 0, WorkshopSync::DescribeRef(ref));
			if (actor) {
				REX::INFO("Trouble mark: it: {}", NpcSync::DescribeMirror(ref->GetFormID()));
				REX::INFO("Trouble mark: its body: {}", GraphInfo::Describe(ref));
			}
		} else {
			REX::INFO("Trouble mark: looking at nothing the game picks");
		}
		const auto around = ActorsWithin(AROUND);
		REX::INFO("Trouble mark: {} NPCs and players within {:.0f}", around.size(), AROUND);
		for (std::size_t i = 0; i < (std::min)(around.size(), MOST_NPCS); ++i) {
			REX::INFO("Trouble mark:   {}", LineOf(*around[i].actor, around[i].away));
		}
		if (const auto bench = BenchNear(*player)) {
			REX::INFO("Trouble mark: settlement {:08X}: {}", bench->GetFormID(), WorkshopSync::DescribeNumbers(bench));
			REX::INFO("Trouble mark: building: {}", WorkshopSync::DescribeShared());
		}
		TakePicture();
	}

	void Press()
	{
		const auto now = Clock::now();
		if (now < nextPress) {
			return;  // a second tap of the same press
		}
		nextPress = now + std::chrono::seconds{ 3 };
		Snapshot("ours");
		const bool joined = Session::LocalId() != 0;
		if (joined) {
			FriendReports::Ask(Session::LocalId(), BugReport::Why::kMark);
		} else {
			BugReport::Write(BugReport::Why::kMark);
		}
	}

	void Frame()
	{
		const auto now = Clock::now();
		const auto player = RE::PlayerCharacter::GetSingleton();
		const bool play = player && player->GetParentCell() && !GameStop::Now() && !OpenMenus::MainMenuOpen();
		if (const auto took = stutters.Frame(now, play)) {
			++stuttersTold;
			REX::INFO("Trouble: the game stood still for {} ms at ({:.0f},{:.0f},{:.0f}) in cell {:08X}", took->count(), player->data.location.x, player->data.location.y,
				player->data.location.z, player->GetParentCell()->GetFormID());
		}
		if (now < nextLook) {
			return;
		}
		nextLook = now + LOOK_EVERY;
		if (!play) {
			walkers.Clear();
			sent.clear();
			return;
		}
		for (const auto& [actor, away] : ActorsWithin(WATCHED)) {
			if (actor->IsDead(false)) {
				continue;
			}
			const auto& at = actor->data.location;
			const bool  seated = actor->DoGetSitSleepState() != RE::SIT_SLEEP_STATE::kNormal;
			if (walkers.Look({ actor->GetFormID(), at.x, at.y, at.z, SpeedOf(*actor), seated }, now)) {
				++walkersTold;
				Unstick(*actor, now);
				if (const auto it = detailed.find(actor->GetFormID()); it != detailed.end() && now - it->second < TroubleRules::SAY_AGAIN) {
					continue;
				}
				detailed[actor->GetFormID()] = now;
				REX::INFO("Trouble: walks and gets nowhere: {}", LineOf(*actor, away));
				REX::INFO("Trouble: around {:08X}: {}", actor->GetFormID(), AroundOf(*actor));
				REX::INFO("Trouble: it: {}", NpcSync::DescribeMirror(actor->GetFormID()));
				REX::INFO("Trouble: its body: {}", GraphInfo::Describe(actor.get()));
			}
		}
		walkers.Tidy(now);
		LookAtSent(now);
	}

	std::string Around(std::uint32_t a_actor)
	{
		const auto actor = SaveGuard::LookUp<RE::Actor>(a_actor);
		return actor ? AroundOf(*actor) : "no such actor";
	}

	std::string Describe()
	{
		return std::format("marks={} walkersTold={} stuttersTold={} watched={} unstuck={} stayedStuck={}", marks, walkersTold, stuttersTold, walkers.Size(), unstuck, stayedStuck);
	}
}

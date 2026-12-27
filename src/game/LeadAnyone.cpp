#include "game/LeadAnyone.h"

#include "game/HookChain.h"
#include "game/RemotePlayers.h"

#include <array>
#include <atomic>
#include <mutex>

namespace LeadAnyone
{
	namespace
	{
		constexpr REL::ID     STEP{ 2210683 };   // +71BD90
		constexpr std::size_t CALL = 0x463;      // +71C1F3
		constexpr REL::ID     WAITS{ 2210686 };  // +71DD80

		using WaitsFn = bool (*)(void*, void*, RE::Actor*, RE::TESObjectREFR*, void*, float, float, bool*, bool*, float*, float*);
		WaitsFn original = nullptr;

		// A friend this much past the wait distance still counts as with it, as our own player on the way there would: the NPC
		// is not to stop and go as they walk along its edge. Of a package that names none, the distance the engine takes.
		constexpr float AMPLE = 1.25f;
		constexpr float UNNAMED = 200.0f;

		struct Friend
		{
			const RE::TESObjectCELL* interior = nullptr;    // its cell, indoors
			const RE::TESWorldSpace* worldspace = nullptr;  // outdoors
			RE::NiPoint3             at;
		};
		constexpr std::size_t MOST = 16;

		std::mutex                 lock;
		std::array<Friend, MOST>   friends;
		std::size_t                count = 0;
		std::atomic<std::uint32_t> walkedOn{ 0 };  // times it walked on with a friend and not our player

		// Where a reference is, as Friend tells it: no two places match unless both have a cell.
		Friend PlaceOf(const RE::TESObjectREFR* a_ref)
		{
			Friend     out;
			const auto cell = a_ref->GetParentCell();
			if (cell && cell->IsInterior()) {
				out.interior = cell;
			} else if (cell) {
				out.worldspace = cell->worldSpace;
			}
			out.at = a_ref->data.location;
			return out;
		}

		// On the engine's AI threads.
		bool Waits(void* a_procedure, void* a_state, RE::Actor* a_npc, RE::TESObjectREFR* a_follower, void* a_goal, float a_radius, float a_wait, bool* a_near, bool* a_known, float* a_npcWay,
			float* a_followerWay)
		{
			const bool wait = original(a_procedure, a_state, a_npc, a_follower, a_goal, a_radius, a_wait, a_near, a_known, a_npcWay, a_followerWay);
			if (!wait || !a_npc || !a_follower || !a_follower->IsPlayerRef()) {
				return wait;
			}
			const auto       npc = PlaceOf(a_npc);
			const float      reach = (a_wait > 0.0f ? a_wait : UNNAMED) * AMPLE;
			std::scoped_lock l{ lock };
			for (std::size_t i = 0; i < count; ++i) {
				const auto& one = friends[i];
				if (one.interior == npc.interior && one.worldspace == npc.worldspace && (npc.interior || npc.worldspace) && one.at.GetSquaredDistance(npc.at) <= reach * reach) {
					walkedOn.fetch_add(1, std::memory_order_relaxed);
					return false;
				}
			}
			return true;
		}
	}

	void Install()
	{
		constexpr std::size_t CALL_STUB = 14;  // what a write_call<5> takes of the trampoline
		const auto            call = HookChain::Site(STEP.id(), CALL, WAITS.address());
		const auto            found = HookChain::AtCall(call, WAITS.address());
		auto&                 trampoline = REL::GetTrampoline();
		if (!found.Chains() || trampoline.free_size() < CALL_STUB) {
			REX::WARN("LeadAnyone: the escort's wait is not asked where 1.11.240 does it, or there is no room: an NPC that leads the way waits for this game's player alone");
			return;
		}
		HookChain::Note(found, "LeadAnyone: the escort's wait");
		original = reinterpret_cast<WaitsFn>(found.target);
		trampoline.write_call<5>(call, &Waits);
	}

	void Update()
	{
		std::array<Friend, MOST> now;
		std::size_t              n = 0;
		for (const auto& one : RemotePlayers::List()) {
			if (one.actor && n < MOST) {
				now[n++] = PlaceOf(one.actor);
			}
		}
		std::scoped_lock l{ lock };
		friends = now;
		count = n;
	}

	void Reset()
	{
		std::scoped_lock l{ lock };
		count = 0;
	}

	std::string Describe()
	{
		std::scoped_lock l{ lock };
		return std::format("leadAnyone on={} friends={} walkedOn={}", original != nullptr, count, walkedOn.load(std::memory_order_relaxed));
	}
}

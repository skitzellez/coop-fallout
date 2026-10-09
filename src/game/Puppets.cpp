#include "game/Puppets.h"

#include "Protocol.h"

namespace Puppets
{
	namespace
	{
		// Actor::Update vtable slot (see RE/A/Actor.h).
		constexpr std::size_t UPDATE_INDEX = 0xCF;

		// The engine periodically re-evaluates AI packages, so the idle package is re-applied.
		constexpr auto IDLE_REFRESH = 2s;

		// Locomotion starts above MOVE_START and stops below MOVE_STOP (units/second).
		constexpr float MOVE_START = 25.0f;
		constexpr float MOVE_STOP = 10.0f;

		struct Puppet
		{
			Kind                                  kind = Kind::kPlayer;
			std::uint32_t                         formId = 0;  // to tell a freed actor's address apart from a new actor
			std::uint32_t                         originalFlags = 0;  // SUPPRESSED_BEHAVIOR bits the actor had before
			Motion                                target;
			bool                                  hasTarget = false;
			bool                                  moving = false;  // locomotion graph is in its moving state
			std::uint8_t                          appliedFlags = 0;  // flags whose animation events were sent
			std::chrono::steady_clock::time_point nextIdleRefresh{};
			std::chrono::steady_clock::time_point nextDrawAttempt{};
			bool                                  redraw = false;  // holster (if drawn) and draw again
			float                                 damageRemoved = 0.0f;  // attack damage multiplier taken away while a puppet
			std::uint32_t                         startsTried = 0;     // moveStart sent / accepted, moveStop sent
			std::uint32_t                         startsAccepted = 0;
			std::uint32_t                         stops = 0;
			std::chrono::steady_clock::time_point nextMoveCheck{};  // when the walk state is next re-asserted
			RE::BSFixedString                     gait;  // see SetGait
			float                                 healthAfterTopUp = 0.0f;  // a stand-in's health when last topped up
			std::chrono::steady_clock::time_point lastAttack{};  // a stand-in's last shot or swing
			std::uint32_t                         gaitTried = 0;
			std::uint32_t                         gaitAccepted = 0;
			float                                 shownHeading = 0.0f;  // where a stand-in is turned to right now
			bool                                  hasShownHeading = false;
		};

		// Debugging knobs for how the travel direction is fed to the graph (dev command "pupdbg").
		std::atomic<bool>  debugSigned{ false };  // fold 0..1 into -0.5..0.5 first
		std::atomic<float> debugScale{ 1.0f };
		std::atomic<int>   debugExtra{ 0 };  // bit 0: Speed*Sampled/Smoothed, bit 1: DirectionDegrees, bit 2: DirectionSmoothed
		std::atomic<bool>  lastSpeedOk{ false };
		std::atomic<bool>  lastDirectionOk{ false };

		std::mutex                                    lock;
		std::unordered_map<const RE::Actor*, Puppet> puppets;
		std::atomic<std::size_t>                      puppetCount{ 0 };

		using UpdateFn = void (*)(RE::Actor*, float);
		std::uintptr_t hookedVtable = 0;
		UpdateFn       originalUpdate = nullptr;

		constexpr auto SUPPRESSED_BEHAVIOR =
			std::to_underlying(RE::Actor::BOOL_FLAGS::kMovementBlocked) |
			std::to_underlying(RE::Actor::BOOL_FLAGS::kAttackingDisabled) |
			std::to_underlying(RE::Actor::BOOL_FLAGS::kCastingDisabled);

		void SuppressBehavior(RE::Actor* a_actor, Kind a_kind)
		{
			a_actor->boolFlags.set(static_cast<RE::Actor::BOOL_FLAGS>(SUPPRESSED_BEHAVIOR));
			if (a_kind == Kind::kPlayer) {
				a_actor->boolFlags.set(RE::Actor::BOOL_FLAGS::kEssential);
			}
		}

		// Damage to a stand-in is meaningless (the real player is elsewhere), and a dying or
		// staggered puppet fights the forced transform, so keep it at full health.
		std::vector<std::pair<std::uint32_t, float>> standInDamage;  // (stand-in, health lost), under lock

		void KeepHealthy(RE::Actor* a_actor)
		{
			const auto values = RE::ActorValue::GetSingleton();
			if (values && values->health) {
				auto&       owner = static_cast<RE::ActorValueOwner&>(*a_actor);
				// The game worked out what the hit did to someone wearing this armor. Melee hits
				// come with no figure in their hit event, so this is the one place it shows.
				// Measured against what the stand-in had after the last top-up, not against its
				// maximum: radiation lowers how far it can be topped up, and that is not a hit.
				const float before = owner.GetActorValue(*values->health);
				owner.RestoreActorValue(*values->health, 100000.0f);
				const float after = owner.GetActorValue(*values->health);
				std::scoped_lock l{ lock };
				if (const auto it = puppets.find(a_actor); it != puppets.end()) {
					const float lost = it->second.healthAfterTopUp - before;
					if (it->second.healthAfterTopUp > 0.0f && lost > 0.5f && standInDamage.size() < 64) {
						standInDamage.emplace_back(a_actor->GetFormID(), lost);
					}
					it->second.healthAfterTopUp = after;
				}
			}
		}

		// A puppet's attacks are for show: what its swings hit was already decided (and reported)
		// by the game that runs the real actor. Returns what was taken away, to give back later.
		float RemoveAttackDamage(RE::Actor* a_actor)
		{
			const auto values = RE::ActorValue::GetSingleton();
			if (!values || !values->attackDamageMult) {
				return 0.0f;
			}
			auto&       owner = static_cast<RE::ActorValueOwner&>(*a_actor);
			const float current = owner.GetActorValue(*values->attackDamageMult);
			if (current <= 0.0f) {
				return 0.0f;
			}
			owner.ModActorValue(RE::ACTOR_VALUE_MODIFIER::kTemporary, *values->attackDamageMult, -current);
			return current;
		}

		// Draws or holsters the weapon to match the remote player. Retried at most once a second,
		// since drawing takes a moment and fails while the puppet's equipment is being changed.
		void MatchWeaponDrawn(RE::Actor* a_actor, const Puppet& a_puppet)
		{
			const bool wantDrawn = (a_puppet.target.flags & Protocol::kWeaponDrawn) != 0;
			const bool drawn = a_actor->GetWeaponMagicDrawn();
			const auto now = std::chrono::steady_clock::now();
			// A redraw holsters first; the next attempt draws.
			const bool holster = a_puppet.redraw && drawn;
			if (now < a_puppet.nextDrawAttempt || (wantDrawn == drawn && !holster)) {
				return;
			}
			a_actor->DrawWeaponMagicHands(wantDrawn && !holster);
			std::scoped_lock l{ lock };
			if (const auto it = puppets.find(a_actor); it != puppets.end()) {
				it->second.nextDrawAttempt = now + 1s;
				it->second.redraw = false;
			}
		}

		// With AI off nothing feeds the animation graph, so we do: Speed/Direction every frame,
		// moveStart/moveStop when the remote player starts or stops, and jump events when they
		// leave or reach the ground.
		void DriveAnimation(RE::Actor* a_actor, const Puppet& a_puppet, bool a_facingTravel)
		{
			static const RE::BSFixedString speedVar{ "Speed" };
			static const RE::BSFixedString directionVar{ "Direction" };
			static const RE::BSFixedString moveStart{ "moveStart" };
			static const RE::BSFixedString moveStop{ "moveStop" };
			static const RE::BSFixedString jumpStart{ "jumpStart" };
			static const RE::BSFixedString jumpFall{ "jumpFall" };
			static const RE::BSFixedString jumpLand{ "jumpLand" };

			const auto  graph = static_cast<RE::IAnimationGraphManagerHolder*>(a_actor);
			const auto& motion = a_puppet.target;

			// Our idea of whether the graph is in its walk state can be wrong: an attack, a hit or a
			// stance change takes the graph out of it (or a passed-on trigger puts it in) without us
			// noticing. So the state is re-asserted a few times a second; the graph refuses a
			// trigger for the state it is already in.
			const auto    now = std::chrono::steady_clock::now();
			const bool    recheck = now >= a_puppet.nextMoveCheck;
			bool          moving = a_puppet.moving;
			std::uint32_t tried = 0, accepted = 0, stopped = 0;
			if (motion.speed > MOVE_START && (!moving || recheck)) {
				const bool ok = graph->NotifyAnimationGraphImpl(moveStart);
				tried = 1;
				accepted = ok ? 1 : 0;
				moving = moving || ok;
			} else if (motion.speed < MOVE_STOP && (moving || recheck)) {
				stopped = graph->NotifyAnimationGraphImpl(moveStop) ? 1 : 0;
				moving = false;
			}
			std::uint32_t gaitTried = 0, gaitAccepted = 0;
			if (recheck && motion.speed > MOVE_START && !a_puppet.gait.empty()) {
				gaitTried = 1;
				gaitAccepted = graph->NotifyAnimationGraphImpl(a_puppet.gait) ? 1 : 0;
			}
			if (tried || stopped || recheck) {
				std::scoped_lock l{ lock };
				if (const auto it = puppets.find(a_actor); it != puppets.end()) {
					it->second.gaitTried += gaitTried;
					it->second.gaitAccepted += gaitAccepted;
					it->second.startsTried += tried;
					it->second.startsAccepted += accepted;
					it->second.stops += stopped;
					if (recheck) {
						it->second.nextMoveCheck = now + 250ms;
					}
				}
			}

			const bool inAir = (motion.flags & Protocol::kInAir) != 0;
			const bool wasInAir = (a_puppet.appliedFlags & Protocol::kInAir) != 0;
			if (inAir && !wasInAir) {
				graph->NotifyAnimationGraphImpl((motion.flags & Protocol::kJumping) ? jumpStart : jumpFall);
			} else if (!inAir && wasInAir) {
				graph->NotifyAnimationGraphImpl(jumpLand);
			}

			float direction = a_facingTravel ? 0.0f : motion.direction;
			if (debugSigned && direction > 0.5f) {
				direction -= 1.0f;
			}
			lastSpeedOk = graph->SetGraphVariableFloat(speedVar, motion.speed < MOVE_STOP ? 0.0f : motion.speed);
			lastDirectionOk = graph->SetGraphVariableFloat(directionVar, direction * debugScale);
			if (const int extra = debugExtra; extra != 0) {
				static const RE::BSFixedString speedSampled{ "SpeedSampled" };
				static const RE::BSFixedString speedSmoothed{ "SpeedSmoothed" };
				static const RE::BSFixedString directionDegrees{ "DirectionDegrees" };
				static const RE::BSFixedString directionSmoothed{ "DirectionSmoothed" };
				const float speed = motion.speed < MOVE_STOP ? 0.0f : motion.speed;
				const float signedTurn = motion.direction > 0.5f ? motion.direction - 1.0f : motion.direction;
				if (extra & 1) {
					graph->SetGraphVariableFloat(speedSampled, speed);
					graph->SetGraphVariableFloat(speedSmoothed, speed);
				}
				if (extra & 2) {
					graph->SetGraphVariableFloat(directionDegrees, signedTurn * 360.0f);
				}
				if (extra & 4) {
					graph->SetGraphVariableFloat(directionSmoothed, direction * debugScale);
				}
			}

			if (moving != a_puppet.moving || motion.flags != a_puppet.appliedFlags) {
				std::scoped_lock l{ lock };
				if (const auto it = puppets.find(a_actor); it != puppets.end()) {
					it->second.moving = moving;
					it->second.appliedFlags = motion.flags;
				}
			}
		}

		void UpdateHook(RE::Actor* a_this, float a_delta)
		{
			if (puppetCount.load(std::memory_order_relaxed) == 0) {
				originalUpdate(a_this, a_delta);
				return;
			}

			std::optional<Puppet> puppet;
			{
				std::scoped_lock l{ lock };
				if (const auto it = puppets.find(a_this); it != puppets.end() && it->second.formId == a_this->GetFormID()) {
					puppet = it->second;
				}
			}

			if (!puppet) {
				originalUpdate(a_this, a_delta);
				return;
			}

			// A mirrored NPC that died here ragdolls normally.
			if (puppet->kind == Kind::kNpc && a_this->IsDead(false)) {
				originalUpdate(a_this, a_delta);
				return;
			}

			SuppressBehavior(a_this, puppet->kind);
			if (puppet->kind == Kind::kPlayer) {
				KeepHealthy(a_this);
			}
			if (puppet->hasTarget) {
				a_this->SetPosition(puppet->target.position, true);
				// With the weapon away the game has no side-step or back-pedal animation: a character
				// turns to face where it runs (only the camera keeps looking ahead). A stand-in kept
				// on the player's view direction would glide sideways with its legs running forward.
				constexpr float TWO_PI = 2.0f * std::numbers::pi_v<float>;
				// With a weapon out the real character side-steps, but a stand-in only has the
				// forward run to play: sideways or backwards it would run on the spot facing its
				// aim while gliding. So it turns to where it runs then too, except for a moment
				// after each shot or swing, when where it aims is what matters.
				const bool      fighting = std::chrono::steady_clock::now() - puppet->lastAttack < 1500ms;
				const bool      facingTravel = puppet->kind == Kind::kPlayer && puppet->target.speed > MOVE_START &&
				                               (!(puppet->target.flags & Protocol::kWeaponDrawn) || !fighting);
				float           heading = puppet->target.heading + (facingTravel ? puppet->target.direction * TWO_PI : 0.0f);
				if (puppet->kind == Kind::kPlayer) {
					// Turn there quickly instead of snapping.
					float       shown = puppet->hasShownHeading ? puppet->shownHeading : heading;
					const float turn = std::remainder(heading - shown, TWO_PI);
					const float step = 10.0f * std::clamp(a_delta, 0.0f, 0.1f);
					shown += std::clamp(turn, -step, step);
					heading = shown;
					std::scoped_lock l{ lock };
					if (const auto it = puppets.find(a_this); it != puppets.end()) {
						it->second.shownHeading = shown;
						it->second.hasShownHeading = true;
					}
				}
				a_this->SetHeading(heading);
				static_cast<RE::ActorState&>(*a_this).moveMode = puppet->target.moveMode;
				DriveAnimation(a_this, *puppet, facingTravel);
				MatchWeaponDrawn(a_this, *puppet);
			}
			a_this->UpdateNoAI(a_delta);
		}

		void InstallHook(RE::Actor* a_actor)
		{
			const auto vtable = *reinterpret_cast<std::uintptr_t*>(a_actor);
			if (hookedVtable == vtable) {
				return;
			}
			if (hookedVtable != 0) {
				// A different actor class (e.g. a creature) would need its own hook.
				REX::WARN("Puppets: actor {:08X} uses an unhooked vtable", a_actor->GetFormID());
				return;
			}

			const auto slot = vtable + sizeof(void*) * UPDATE_INDEX;
			originalUpdate = *reinterpret_cast<UpdateFn*>(slot);
			const auto hook = reinterpret_cast<std::uintptr_t>(&UpdateHook);
			REL::WriteSafeData(slot, hook);
			hookedVtable = vtable;
			REX::INFO("Puppets: hooked actor update (vtable {:X})", vtable);
		}

		// Activation (pressing E) is handled by the base form. Puppets must not start the
		// base NPC's dialogue or show an activation prompt.
		constexpr std::size_t ACTIVATE_INDEX = 0x40;       // TESForm::Activate
		constexpr std::size_t ACTIVATE_TEXT_INDEX = 0x60;  // TESBoundObject::GetActivateText

		using ActivateFn = bool (*)(RE::TESForm*, RE::TESObjectREFR*, RE::TESObjectREFR*, RE::TESBoundObject*, std::int32_t);
		using ActivateTextFn = bool (*)(RE::TESBoundObject*, RE::TESObjectREFR*, RE::BSString&);
		std::uintptr_t hookedBaseVtable = 0;
		ActivateFn     originalActivate = nullptr;
		ActivateTextFn originalActivateText = nullptr;

		bool IsPuppetRef(RE::TESObjectREFR* a_ref)
		{
			const auto actor = a_ref ? a_ref->As<RE::Actor>() : nullptr;
			return actor && IsPuppet(actor);
		}

		bool ActivateHook(RE::TESForm* a_this, RE::TESObjectREFR* a_itemActivated, RE::TESObjectREFR* a_actionRef, RE::TESBoundObject* a_objectToGet, std::int32_t a_count)
		{
			if (IsPuppetRef(a_itemActivated)) {
				return false;
			}
			return originalActivate(a_this, a_itemActivated, a_actionRef, a_objectToGet, a_count);
		}

		bool ActivateTextHook(RE::TESBoundObject* a_this, RE::TESObjectREFR* a_itemActivated, RE::BSString& a_result)
		{
			if (IsPuppetRef(a_itemActivated)) {
				const char* name = a_itemActivated->GetDisplayFullName();
				name = name ? name : "";
				a_result.Set(name, std::strlen(name));
				return true;
			}
			return originalActivateText(a_this, a_itemActivated, a_result);
		}

		void InstallActivationHooks(RE::Actor* a_actor)
		{
			const auto base = a_actor->GetObjectReference();
			if (!base) {
				return;
			}
			const auto vtable = *reinterpret_cast<std::uintptr_t*>(base);
			if (hookedBaseVtable == vtable) {
				return;
			}
			if (hookedBaseVtable != 0) {
				REX::WARN("Puppets: base form of {:08X} uses an unhooked vtable", a_actor->GetFormID());
				return;
			}

			const auto activateSlot = vtable + sizeof(void*) * ACTIVATE_INDEX;
			const auto textSlot = vtable + sizeof(void*) * ACTIVATE_TEXT_INDEX;
			originalActivate = *reinterpret_cast<ActivateFn*>(activateSlot);
			originalActivateText = *reinterpret_cast<ActivateTextFn*>(textSlot);
			REL::WriteSafeData(activateSlot, reinterpret_cast<std::uintptr_t>(&ActivateHook));
			REL::WriteSafeData(textSlot, reinterpret_cast<std::uintptr_t>(&ActivateTextHook));
			hookedBaseVtable = vtable;
			REX::INFO("Puppets: hooked NPC activation (vtable {:X})", vtable);
		}
	}

	void Register(RE::Actor* a_actor, Kind a_kind)
	{
		if (!a_actor) {
			return;
		}
		InstallHook(a_actor);
		if (a_kind == Kind::kPlayer) {
			InstallActivationHooks(a_actor);
		}
		const auto originalFlags = a_actor->boolFlags.underlying() & SUPPRESSED_BEHAVIOR;
		SuppressBehavior(a_actor, a_kind);
		a_actor->InitiateDoNothingPackage();

		std::optional<float> alreadyRemoved;
		{
			std::scoped_lock l{ lock };
			if (const auto it = puppets.find(a_actor); it != puppets.end() && it->second.formId == a_actor->GetFormID()) {
				alreadyRemoved = it->second.damageRemoved;
			}
		}
		const float damageRemoved = alreadyRemoved ? *alreadyRemoved : RemoveAttackDamage(a_actor);

		std::scoped_lock l{ lock };
		puppets.insert_or_assign(a_actor, Puppet{
			.kind = a_kind,
			.formId = a_actor->GetFormID(),
			.originalFlags = originalFlags,
			.nextIdleRefresh = std::chrono::steady_clock::now() + IDLE_REFRESH,
			.damageRemoved = damageRemoved,
		});
		puppetCount = puppets.size();
	}

	void Unregister(RE::Actor* a_actor)
	{
		std::scoped_lock l{ lock };
		puppets.erase(a_actor);
		puppetCount = puppets.size();
	}


	bool IsPuppet(const RE::Actor* a_actor)
	{
		std::scoped_lock l{ lock };
		const auto it = puppets.find(a_actor);
		return it != puppets.end() && it->second.kind == Kind::kPlayer && it->second.formId == a_actor->GetFormID();
	}

	void ReleaseNpc(RE::Actor* a_actor, bool a_pickPackage)
	{
		std::uint32_t originalFlags = 0;
		float         damageRemoved = 0.0f;
		{
			std::scoped_lock l{ lock };
			if (const auto it = puppets.find(a_actor); it != puppets.end()) {
				originalFlags = it->second.originalFlags;
				damageRemoved = it->second.damageRemoved;
			}
		}
		Unregister(a_actor);
		// Its attacks count again.
		if (const auto values = RE::ActorValue::GetSingleton(); damageRemoved > 0.0f && values && values->attackDamageMult) {
			static_cast<RE::ActorValueOwner&>(*a_actor).ModActorValue(RE::ACTOR_VALUE_MODIFIER::kTemporary, *values->attackDamageMult, damageRemoved);
		}
		// Clear only what we set; a script may have blocked the NPC on purpose.
		a_actor->boolFlags.reset(static_cast<RE::Actor::BOOL_FLAGS>(SUPPRESSED_BEHAVIOR & ~originalFlags));
		// Drop the do-nothing package and pick the NPC's own again.
		if (a_pickPackage) {
			RE::Console::ExecuteCommand(std::format("{:08X}.evp", a_actor->GetFormID()).c_str());
		}
	}

	std::string Debug(std::string_view a_args)
	{
		std::istringstream in{ std::string{ a_args } };
		std::string        mode;
		float              scale = 1.0f;
		if (in >> mode >> scale) {
			debugSigned = mode == "signed";
			debugScale = scale;
			int extra = 0;
			if (in >> extra) {
				debugExtra = extra;
			}
		}
		return std::format("direction: {} x{} | last SetGraphVariableFloat: Speed={} Direction={}", debugSigned ? "signed" : "unsigned",
			debugScale.load(), lastSpeedOk.load(), lastDirectionOk.load());
	}

	std::string Describe()
	{
		std::scoped_lock l{ lock };
		std::string      out = std::format("puppets={}", puppets.size());
		for (const auto& [actor, puppet] : puppets) {
			if (puppet.kind != Kind::kPlayer && puppet.startsTried == 0 && !(puppet.hasTarget && puppet.target.speed > MOVE_START)) {
				continue;  // an NPC that has not moved
			}
			out += std::format(" [{:08X} moving={} speed={:.0f} dir={:.2f} moveMode={:04X} flags={:02X} moveStart={}/{} moveStop={} gait={}/{}]",
				puppet.formId, puppet.moving, puppet.target.speed, puppet.target.direction, puppet.target.moveMode, puppet.target.flags,
				puppet.startsAccepted, puppet.startsTried, puppet.stops, puppet.gaitAccepted, puppet.gaitTried);
		}
		return out;
	}

	void RedrawWeapon(RE::Actor* a_actor)
	{
		std::scoped_lock l{ lock };
		if (const auto it = puppets.find(a_actor); it != puppets.end()) {
			it->second.redraw = true;
			it->second.nextDrawAttempt = std::chrono::steady_clock::now() + 1s;  // let the equipping finish
		}
	}

	std::vector<std::pair<std::uint32_t, float>> TakeStandInDamage()
	{
		std::scoped_lock l{ lock };
		return std::exchange(standInDamage, {});
	}

	void NoteAttack(RE::Actor* a_actor)
	{
		std::scoped_lock l{ lock };
		if (const auto it = puppets.find(a_actor); it != puppets.end()) {
			it->second.lastAttack = std::chrono::steady_clock::now();
		}
	}

	void SetGait(RE::Actor* a_actor, const std::string& a_trigger)
	{
		std::scoped_lock l{ lock };
		if (const auto it = puppets.find(a_actor); it != puppets.end()) {
			it->second.gait = a_trigger.c_str();
		}
	}

	void SetTarget(RE::Actor* a_actor, const Motion& a_motion)
	{
		std::scoped_lock l{ lock };
		if (const auto it = puppets.find(a_actor); it != puppets.end()) {
			it->second.target = a_motion;
			it->second.hasTarget = true;
		}
	}

	void Tick()
	{
		const auto now = std::chrono::steady_clock::now();

		std::vector<std::pair<const RE::Actor*, std::uint32_t>> due;
		{
			std::scoped_lock l{ lock };
			for (auto& [actor, puppet] : puppets) {
				if (now >= puppet.nextIdleRefresh) {
					puppet.nextIdleRefresh = now + IDLE_REFRESH;
					due.emplace_back(actor, puppet.formId);
				}
			}
		}

		// The owners (RemotePlayers, NpcSync) unregister actors the game deleted, but only on their
		// next update; never touch an actor that may already be gone.
		for (const auto& [actor, formId] : due) {
			const auto live = RE::TESForm::GetFormByID<RE::Actor>(formId);
			if (live == actor && !live->IsDead(false)) {
				live->InitiateDoNothingPackage();
			}
		}
	}
}

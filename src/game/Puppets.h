#pragma once

// Puppets are actors driven entirely by us: remote players' stand-ins, and NPCs whose AI runs in
// another player's game. Their AI update is replaced with the engine's no-AI update, and their
// transform and animation state are forced to a target every frame.
namespace Puppets
{
	// How a puppet should be positioned and animated.
	struct Motion
	{
		RE::NiPoint3  position;
		float         heading = 0.0f;    // radians
		float         speed = 0.0f;      // units/second
		float         direction = 0.0f;  // travel relative to heading, fraction of a turn (0 fwd, 0.25 right, 0.5 back)
		std::uint16_t moveMode = 0;      // ActorState::moveMode bits of the remote player
		std::uint8_t  flags = 0;         // Protocol::StateFlags
	};

	enum class Kind
	{
		kPlayer,  // a remote player's stand-in: can't be hurt, activated or killed
		kNpc,     // a world NPC mirrored from its owner: can be hurt and killed normally
	};

	// Marks an actor as a puppet. Installs the hooks on first use.
	void Register(RE::Actor* a_actor, Kind a_kind = Kind::kPlayer);
	void Unregister(RE::Actor* a_actor);

	// True for remote players' stand-ins (not mirrored NPCs).
	[[nodiscard]] bool IsPuppet(const RE::Actor* a_actor);

	// Unregisters a mirrored NPC and gives it back to its own AI.
	// a_pickPackage = false: only stops driving it (before a save, when it is registered again
	// right after; telling a just-created actor to pick a package then has closed the game).
	void ReleaseNpc(RE::Actor* a_actor, bool a_pickPackage = true);

	// The puppet's equipment changed: draw the weapon again once it is in place. (Drawing before
	// the weapon arrives leaves the actor flagged as drawn but empty-handed, and then it can't
	// play attacks.)
	void RedrawWeapon(RE::Actor* a_actor);

	// Health stand-ins lost since the last call (stand-in form ID, amount): what hit them hurt
	// the player they stand for.
	[[nodiscard]] std::vector<std::pair<std::uint32_t, float>> TakeStandInDamage();

	// A stand-in's player just fired or swung: it keeps facing where they aim for a moment.
	void NoteAttack(RE::Actor* a_actor);

	// The gait a four-legged creature's owner last put it in ("ToTrotForward"...). The copy is
	// put back into it while it moves: its graph has no "moveStart", and a gait change that
	// arrives while it is mid-turn or mid-attack is refused and would leave it gliding.
	void SetGait(RE::Actor* a_actor, const std::string& a_trigger);

	// Sets the puppet's target motion; applied on the actor's next update.
	void SetTarget(RE::Actor* a_actor, const Motion& a_motion);

	// Debugging: what every puppet is being driven with.
	[[nodiscard]] std::string Describe();
	std::string               Debug(std::string_view a_args);

	// Periodic maintenance; call once per frame from the main thread.
	void Tick();
}

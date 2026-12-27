#include "game/Dialogue.h"
#include "game/GameStop.h"
#include "game/Hud.h"
#include "game/MenuInput.h"
#include "game/OpenMenus.h"

#include "game/ForeignScene.h"
#include "game/NpcSync.h"
#include "game/Papyrus.h"
#include "game/PlacedScenes.h"
#include "game/Puppets.h"
#include "game/QuestSync.h"
#include "game/RemoteEdits.h"
#include "game/RemotePlayers.h"
#include "game/SaveGuard.h"
#include "game/SceneClaim.h"
#include "game/SceneLeft.h"
#include "game/StalledDialogue.h"
#include "game/Story.h"
#include "game/StrandedDialogue.h"

namespace Dialogue
{
	namespace
	{
		using Clock = std::chrono::steady_clock;

		// The engine's MenuTopicManager, the one IsPlayerInDialogue reads (next to PlayerCamera's 4796065).
		// CommonLibF4's RE::MenuTopicManager::GetSingleton() reads ID 4796375, which is MenuControls'
		// singleton (the same as ID::MenuControls::Singleton): read through it, menuOpen was always set
		// and the speaker always none, whatever the player was doing. The wrong ID is the library's
		// (ID::MenuTopicManager::Singleton in RE/IDs.h); lib/commonlibf4 is a submodule kept as published,
		// so the right one is used here instead.
		constexpr REL::ID TOPIC_MANAGER{ 4796064 };

		// The reset every conversation ends with (SpeakerShutMenu's last step; starting one runs it too):
		// it lets go of the conversation's input layer, which is what takes the player's weapons, Pip-Boy
		// and workshop, and clears menuOpen. It needs no speaker and leaves scenes alone, and allowInput too.
		// For a conversation left without its speaker (Frame, StrandedDialogue) it is all that is needed.
		constexpr REL::ID RESET_MENU{ 2227138 };

		// The game's own end of a conversation, MenuTopicManager::SpeakerShutMenu (+BB0720, ID 2227155): (the manager, an
		// actor to let go of or none for the manager's speaker, the player's current scene or none, whether to close the
		// menu). The engine ends a conversation with it when the player is moved (the PositionPlayerEvent sink, +BAEE80, ID
		// 2227137: the player's scene, closing), when the speaker's process leaves high or its scene's player walked away
		// (Actor::UpdateInDialogue, +C7BF40, ID 2229971), and in the manager's own update once the player's scene is no
		// player-dialogue scene (+BAF9C0, ID 2227151). With menuOpen set and a speaker it: lets the speaker go
		// (SetDialogueWithPlayer false, vtable 0x52; ForceDetect of the player; its package looked at again); walks the
		// player out of their current scene if it is a player-dialogue scene not flagged NoPlayerExitDialogue
		// (BGSScene::flags bits 5 and 6: SetPlayerWalkAway +638A20 ID 2206861, then the jump to its walk-away phase or
		// its end, +638B80 ID 2206862); then the reset (+BAEED0) and, closing, DialogueMenuUtils::CloseMenu (+1083C50,
		// ID 2249659). Without menuOpen, without a speaker, or passed a scene that is not the player's, it does nothing.
		constexpr REL::ID SPEAKER_SHUT_MENU{ 2227155 };

		// Being in dialogue without the dialogue menu this long is logged, with what holds the player.
		constexpr auto HELD_REPORT = std::chrono::seconds(10);

		StrandedDialogue::Watch   watch;
		std::uint32_t             ended = 0;
		Clock::time_point         heldSince{};
		bool                      heldReported = false;
		bool                      wrongManagerReported = false;

		void ResetMenu(RE::MenuTopicManager* a_manager)
		{
			using func_t = void (*)(RE::MenuTopicManager*);
			static REL::Relocation<func_t> func{ RESET_MENU };
			func(a_manager);
		}

		void SpeakerShutMenu(RE::MenuTopicManager* a_manager, RE::Actor* a_speaker, RE::BGSScene* a_playerScene, bool a_closeMenu)
		{
			using func_t = void (*)(RE::MenuTopicManager*, RE::Actor*, RE::BGSScene*, bool);
			static REL::Relocation<func_t> func{ SPEAKER_SHUT_MENU };
			func(a_manager, a_speaker, a_playerScene, a_closeMenu);
		}

		// Whether a conversation holds our player with input off and nothing moving (StalledDialogue.h, WatchStall).
		StalledDialogue::Watch stall;
		std::uint32_t          stallScenesStopped = 0;
		bool                   stallGaveUpReported = false;
		std::uint32_t          endedEngineWay = 0;  // forced ends SpeakerShutMenu closed (Close)

		RE::BGSScene* PlayerScene()
		{
			const auto player = RE::PlayerCharacter::GetSingleton();
			return player ? player->GetCurrentScene() : nullptr;
		}

		// How long our player's scene keeps a claim on its NPCs (SceneClaim.h), looked at every frame (Frame).
		SceneClaim::Watch sceneClaim;
		std::uint32_t     sceneClaimsCapped = 0;  // stretches of a scene whose claim ran out (said once each)

		// The scene our player is in when another game's NPCs play it (ForeignScene.h): looked at a few times a second while
		// there is one, stopped here once it has been for the grace, and its NPCs not claimed (Holds).
		ForeignScene::Watch foreign;
		ForeignScene::Guard guard;
		ForeignScene::Facts sceneFacts;
		Clock::time_point   sceneLooked{};
		constexpr auto      SCENE_LOOK = std::chrono::milliseconds(100);
		std::uint32_t       foreignStopped = 0;  // scenes stopped here
		ForeignScene::Talk  talk;
		// The scene a friend's stage started here with our player in it, once nobody of it is by them (SceneLeft.h).
		SceneLeft::Watch  left;
		Clock::time_point leftLooked{};
		std::uint32_t     leftStopped = 0, leftReplayed = 0;
		SceneLeft::Facts  leftFacts;  // the last look's, for Describe
		std::uint32_t     leftBy = 0;  // who of it is by our player
		std::uint32_t       activatedRef = 0;  // what our player activated last, and when
		Clock::time_point   activatedAt{};

		std::uint32_t       standScene = 0;  // the scene our player was in at the last look, and since when
		Clock::time_point   standSince{};
		std::uint32_t       playedHere = 0;  // scenes of another game's NPCs our player stood by, played here (said once each)
		std::uint32_t       saidScene = 0;

		// How far the nearest friend stands from the NPC, by their game's word.
		float NearestFriend(const RE::Actor* a_actor)
		{
			const auto cell = a_actor->GetParentCell();
			if (!cell) {
				return ForeignScene::FAR;
			}
			const auto&             pos = a_actor->data.location;
			const auto              world = cell->IsInterior() ? nullptr : cell->worldSpace;
			const RemoteEdits::Spot at{ cell->IsInterior() ? cell->GetFormID() : 0, world ? world->GetFormID() : 0, pos.x, pos.y, pos.z };
			float      nearest = ForeignScene::FAR;
			for (const auto& one : RemotePlayers::List()) {
				if (one.state) {
					const auto spot = RemoteEdits::SpotOf(*one.state);
					if (RemoteEdits::SameSpace(spot, at)) {
						nearest = std::min(nearest, RemoteEdits::Distance(spot, at));
					}
				}
			}
			return nearest;
		}

		ForeignScene::Facts LookAtScene()
		{
			ForeignScene::Facts facts;
			facts.menu = OpenMenus::Open(OpenMenus::Menu::kDialogue);
			bool activated = false;
			if (facts.menu) {
				const auto topics = TopicManager();
				const auto speaker = topics ? topics->speaker.get() : nullptr;
				activated = speaker && speaker->GetFormID() == activatedRef && Clock::now() - activatedAt < ForeignScene::ACTIVATION;
			}
			facts.talking = talk.Update(facts.menu, activated);
			const auto scene = PlayerScene();
			if (!scene) {
				standScene = 0;
				return facts;
			}
			facts.scene = scene->GetFormID();
			if (facts.scene != standScene) {
				standScene = facts.scene;
				standSince = Clock::now();
			}
			const auto player = RE::PlayerCharacter::GetSingleton();
			const auto quest = scene->parentQuest ? scene->parentQuest->GetFormID() : 0;
			const auto moved = QuestSync::FriendMovedAt(quest);
			facts.shared = scene->parentQuest && QuestSync::SharesHere(scene->parentQuest);
			const auto lists = RE::ProcessLists::GetSingleton();
			if (!facts.shared || facts.talking || !lists) {
				return facts;
			}
			const auto me = NpcSync::LocalPlayer();
			for (const auto& handle : lists->highActorHandles) {
				const auto ptr = handle.get();
				const auto actor = ptr.get();
				if (!actor || actor->IsPlayerRef() || actor->GetCurrentScene() != scene) {
					continue;
				}
				const auto id = actor->GetFormID();
				const auto session = NpcSync::SessionId(id);
				if (!session) {
					continue;  // not one the session shares (a friend's stand-in, a creature of ours)
				}
				const auto owner = NpcSync::Owner(session);
				if (owner == 0 || owner == me || PlacedScenes::Holds(id)) {
					facts.ourNpcs = true;
				} else {
					facts.foreignNpcs = true;
					const ForeignScene::Stand stand{ .ours = actor->data.location.GetDistance(player->data.location), .theirs = NearestFriend(actor),
						.theirsTalking = NpcSync::PeerTalksTo(session), .movedOn = moved && *moved > standSince, .sessions = facts.scene == QuestSync::SessionScene() };
					const bool plays = ForeignScene::OursToPlay(stand);
					facts.oursToPlay = facts.oursToPlay || plays;
					facts.beside = facts.beside || (stand.ours <= ForeignScene::BESIDE && !stand.theirsTalking && !stand.movedOn);
					if (plays && saidScene != facts.scene) {
						saidScene = facts.scene;
						++playedHere;
						REX::INFO("Dialogue: scene {:08X} of quest {:08X} is ours to play: our player stands by {:08X} ({:.0f} units, the nearest friend {}), which player {}'s game ran", facts.scene, quest, id,
							stand.ours, stand.theirs == ForeignScene::FAR ? std::string("elsewhere") : std::format("{:.0f}", stand.theirs), owner);
					}
				}
			}
			return facts;
		}

		// The scene facts as of the last look, looked at again after SCENE_LOOK.
		const ForeignScene::Facts& SceneNow(Clock::time_point a_now)
		{
			if (a_now - sceneLooked >= SCENE_LOOK) {
				sceneLooked = a_now;
				sceneFacts = LookAtScene();
			}
			return sceneFacts;
		}

		void StopForeignScene()
		{
			const auto now = Clock::now();
			if (!sceneFacts.scene && now - sceneLooked < SCENE_LOOK) {
				return;  // out of any scene a moment ago: nothing to look at
			}
			const auto verdict = foreign.Update(SceneNow(now), now);
			if (verdict != ForeignScene::Verdict::kStop) {
				return;
			}
			const auto scene = PlayerScene();
			if (!scene || scene->GetFormID() != foreign.Foreign()) {
				return;
			}
			++foreignStopped;
			REX::INFO("Dialogue: stopping scene {:08X} of quest {:08X} here: it holds our player, and the NPCs in it are run by another game, whose player plays it (stop {} of {})",
				scene->GetFormID(), scene->parentQuest ? scene->parentQuest->GetFormID() : 0, foreign.Stops(), ForeignScene::MAX_TRIES);
			if (scene->parentQuest) {
				guard.Stopped(scene->parentQuest->GetFormID(), now);
			}
			// A menu the scene opened is the other game's conversation: ended as a forced one is (Close). That walks our player out of
			// the scene, so the scene is stopped below whether it still holds them or not. It can open the menu once more as it
			// stops: the retry ends that too.
			if (OpenMenus::Open(OpenMenus::Menu::kDialogue)) {
				REX::INFO("Dialogue: closing the dialogue menu scene {:08X} opened: it is the other game's conversation, not one our player started", scene->GetFormID());
				End(true);
			}
			Papyrus::CallMethod(scene, "Scene", "Stop", true);
		}

		bool InDialogue();

		// Stops the scene a friend's stage left our player standing in (SceneLeft.h), and plays the E it swallowed again.
		void StopLeftScene()
		{
			const auto now = Clock::now();
			if (now - leftLooked < SCENE_LOOK) {
				return;
			}
			leftLooked = now;
			const auto        player = RE::PlayerCharacter::GetSingleton();
			const auto        scene = PlayerScene();
			const auto        sessions = QuestSync::SessionScene();
			SceneLeft::Facts  facts;
			facts.scene = scene && scene->parentQuest && !Story::InOpening() && QuestSync::SharesHere(scene->parentQuest) ? scene->GetFormID() : 0;
			if (facts.scene) {
				facts.whose = facts.scene == sessions ? SceneLeft::Whose::kSession : QuestSync::FriendMoved(scene->parentQuest->GetFormID()) ? SceneLeft::Whose::kFriends : SceneLeft::Whose::kOurs;
			}
			facts.menu = OpenMenus::Open(OpenMenus::Menu::kDialogue) || InDialogue();
			facts.paused = Hud::LoadingScreenUp() || !Hud::IsSettled() || GameStop::Now();
			if (const auto lists = facts.scene ? RE::ProcessLists::GetSingleton() : nullptr) {
				facts.people = std::ranges::any_of(lists->highActorHandles, [&](const auto& a_handle) {
					const auto actor = a_handle.get();
					const bool by = actor && !actor->IsPlayerRef() && !actor->IsDead(false) && actor->GetCurrentScene() == scene &&
					       actor->data.location.GetDistance(player->data.location) <= SceneLeft::NEAR;
					leftBy = by ? actor->GetFormID() : 0;
					return by;
				});
			}
			leftFacts = facts;
			if (left.Update(facts, now)) {
				++leftStopped;
				const auto quest = scene->parentQuest ? scene->parentQuest->GetFormID() : 0;
				REX::INFO("Dialogue: stopping scene {:08X} of quest {:08X} here: it holds our player, who has come to it by a friend's stages, and {} (stop {} of {}); no NPC talks to a player in a scene",
					scene->GetFormID(), quest, facts.people ? "they talk to somebody else" : "nobody of it is by them", left.Tries(), SceneLeft::MAX_TRIES);
				if (quest) {
					guard.Stopped(quest, now);  // a stage the stopped scene's end sets is not our player's progress
				}
				Papyrus::CallMethod(scene, "Scene", "Stop", true);
			}
			if (const auto npc = left.TakeAgain(player && !scene && !facts.menu && !facts.paused, now)) {
				const auto actor = SaveGuard::LookUp<RE::Actor>(npc);
				if (actor && !actor->IsDeleted() && !actor->IsDead(false) && !actor->IsInCombat() && actor->data.location.GetDistance(player->data.location) <= 300.0f) {
					++leftReplayed;
					REX::INFO("Dialogue: our E on {:08X}, which that scene swallowed, is played again", npc);
					actor->ActivateRef(player, nullptr, 1, false, false, false);
				}
			}
		}

		// The engine's own test: menuOpen, or the camera in its dialogue state. It reads the MenuTopicManager
		// and the PlayerCamera without checking that they are there.
		bool InDialogue()
		{
			return RE::PlayerCamera::GetSingleton() && RE::IsPlayerInDialogue();
		}

		// Out of dialogue: nothing known of a conversation, nothing waited for.
		void Forget()
		{
			watch.Reset();
			heldSince = {};
			heldReported = false;
		}

		// The player kept in dialogue (no weapons, Pip-Boy or workshop) with no dialogue menu to talk in
		// is logged once, with what keeps them there, whatever the cause. Called while in dialogue.
		void ReportHeld(RE::MenuTopicManager* a_topics, RE::TESObjectREFR* a_speaker, bool a_menu, bool a_ours, Clock::time_point a_now)
		{
			if (a_menu) {
				heldSince = {};
				heldReported = false;
				return;
			}
			if (heldSince == Clock::time_point{}) {
				heldSince = a_now;
			}
			if (heldReported || a_now - heldSince < HELD_REPORT) {
				return;
			}
			heldReported = true;
			const auto actor = a_speaker ? a_speaker->As<RE::Actor>() : nullptr;
			const auto scene = PlayerScene();
			REX::WARN("Dialogue: the player has been in dialogue without the dialogue menu for {} s: menuOpen={} speaker={:08X} disabled={} deleted={} standIn={} ours={} scene={:08X} quest={:08X}",
				std::chrono::duration_cast<std::chrono::seconds>(HELD_REPORT).count(), a_topics->menuOpen, a_speaker ? a_speaker->GetFormID() : 0,
				a_speaker && a_speaker->IsDisabled(), a_speaker && a_speaker->IsDeleted(), actor && Puppets::IsPuppet(actor), a_ours, scene ? scene->GetFormID() : 0,
				scene && scene->parentQuest ? scene->parentQuest->GetFormID() : 0);
		}

		// Who runs a_ref for the session, if another game does (0: our game, nobody, or no NPC the session shares).
		std::uint32_t RunnerElsewhere(const RE::TESObjectREFR* a_ref)
		{
			const auto session = a_ref ? NpcSync::SessionId(a_ref->GetFormID()) : 0;
			if (!session || PlacedScenes::Holds(a_ref->GetFormID())) {
				return 0;  // a creature of ours, or one of a town scene our game plays
			}
			const auto owner = NpcSync::Owner(session);
			return owner != NpcSync::LocalPlayer() ? owner : 0;
		}

		// The people of our player's conversation: whether anyone says a line, and whether another game runs its scene.
		struct People
		{
			bool talking = false;         // its speaker, our player, or anyone in the player's scene (NPCs talk among themselves
			                              // while the player waits, the manager's speaker silent)
			StalledDialogue::Line line;   // which: the first one's found
			bool sceneElsewhere = false;  // the scene has people, and another game runs every one of them
		};

		// The line a_actor is saying. Its item's response may be the next one already (the game moves it on as a line
		// starts), but it stands still while the line is said, which is all a name needs.
		StalledDialogue::Line LineOf(const RE::Actor* a_actor)
		{
			const auto process = a_actor ? a_actor->currentProcess : nullptr;
			const auto high = process ? process->high : nullptr;
			if (!high) {
				return {};
			}
			const auto  item = high->greetTopic;
			const char* text = high->strVoiceSubtitle.c_str();
			return { item && item->info ? item->info->GetFormID() : 0, item ? item->currentResponse : 0, text && *text ? std::hash<std::string_view>{}(text) : 0 };
		}

		People LookAtPeople(const RE::TESObjectREFR* a_speaker, const RE::BGSScene* a_scene)
		{
			People     people;
			const auto player = RE::PlayerCharacter::GetSingleton();
			const auto says = [&people](const RE::Actor* a_actor) {
				if (!people.talking && a_actor && a_actor->IsTalking()) {
					people.talking = true;
					people.line = LineOf(a_actor);
				}
			};
			says(a_speaker ? a_speaker->As<RE::Actor>() : nullptr);
			people.talking = people.talking || (a_speaker && a_speaker->IsTalking());  // a speaker that is no actor (an intercom)
			says(player);
			const auto lists = RE::ProcessLists::GetSingleton();
			if (!a_scene || !lists) {
				return people;
			}
			bool elsewhere = false;
			bool here = false;
			for (const auto& handle : lists->highActorHandles) {
				const auto ptr = handle.get();
				const auto actor = ptr.get();
				if (!actor || actor->IsPlayerRef() || actor->GetCurrentScene() != a_scene) {
					continue;
				}
				says(actor);
				(RunnerElsewhere(actor) ? elsewhere : here) = true;
			}
			people.sceneElsewhere = elsewhere && !here;
			return people;
		}

		// The player-dialogue actions of a_scene's current phase: how many, and how many are running (what +639680, ID
		// 2206872, looks for before the manager's update lets the player answer: a kPlayerDialogue action whose status is
		// running and not complete). Read from the actions' own fields: +639680 itself starts the action it finds.
		std::pair<std::uint32_t, std::uint32_t> PlayerDialogueActions(const RE::BGSScene* a_scene)
		{
			std::uint32_t inPhase = 0;
			std::uint32_t running = 0;
			if (!a_scene) {
				return { inPhase, running };
			}
			const auto phase = a_scene->currentActivePhase;
			for (const auto action : a_scene->actions) {
				if (!action || action->GetActionType() != RE::SCENE_ACTION_TYPE::kPlayerDialogue || phase < action->startPhase || phase > action->endPhase) {
					continue;
				}
				++inPhase;
				using Status = RE::BGSSceneAction::Status;
				running += action->status.any(Status::kRunning) && !action->status.any(Status::kComplete) ? 1 : 0;
			}
			return { inPhase, running };
		}

		// What the manager's update (+BAF9C0, ID 2227151) asks before it sets allowInput, as it stood: the menu shown
		// (overSceneActor, +0x59), no enter-dialogue idle pending (needEnterDialogueAction, +0x54), the button timer run out
		// (buttonShowTimer, +0x38), the player in a scene with showHelpButton (+0x53), the dialogue camera up or else the
		// speaker in the player's sight (+C96FA0, ID 2230188: not read here, it books a sight check), a running
		// player-dialogue action in the scene's current phase. And the player's own AI package: the rig's follow bot drives
		// the player on one, and none of these reads it.
		std::string Gates(const RE::MenuTopicManager* a_topics, const RE::BGSScene* a_scene)
		{
			const auto camera = RE::PlayerCamera::GetSingleton();
			const bool dialogueCamera = camera && camera->QCameraEquals(RE::CameraStates::kDialogue);
			const auto [inPhase, running] = PlayerDialogueActions(a_scene);
			const auto player = RE::PlayerCharacter::GetSingleton();
			const auto process = player ? player->currentProcess : nullptr;
			const auto package = process ? process->currentPackage.package : nullptr;
			return std::format("menuOpen={} shown={} needEnter={} buttonTimer={:.1f} helpButton={} canSkip={} shutMenu={} dialogueCamera={} playerDialogueActions={}/{} "
							   "sceneFlags={:X} playerPackage={:08X} allowInput={} menuMode={}",
				a_topics->menuOpen, a_topics->overSceneActor, a_topics->needEnterDialogueAction, a_topics->buttonShowTimer, a_topics->showHelpButton, a_topics->canSkip,
				a_topics->shutMenu, dialogueCamera, running, inPhase, a_scene ? a_scene->flags : 0u, package ? package->GetFormID() : 0u, a_topics->allowInput, GameStop::MenuMode().value_or(0));
		}

		// Which scene Close stops with the conversation.
		enum class StopScene
		{
			kNone,
			kSpeakers,  // our player's, if the speaker plays it with them
			kPlayers,   // our player's
		};

		struct Closed
		{
			bool engineWay = false;     // the engine's own end closed it
			bool sceneStopped = false;  // and its scene was stopped
		};

		// The one forced end of a conversation (End, and the stall guard below). The game's own (SpeakerShutMenu, +BB0720)
		// while the menu is open with a live speaker: the speaker's side and package, the player walked out of a dialogue
		// scene, the reset and the menu's close. The bare reset alone (+BAEED0) left the player in the scene and the speaker in
		// its dialogue package: the joiner, ended so by `dialogue reset`, held Arturo for 18 minutes (SceneClaim.h). Else, or
		// with the conversation still open after it, the old way: the speaker's side and the reset. Then the scene, if that one
		// still holds the player (a scene starts the menu again as soon as it is reset), and the menu: it stayed up after the
		// bare reset (the rig, 2026-11-26), and a hide while the conversation still held the speaker crashed the game
		// (MenuMessages), so it goes last.
		Closed Close(RE::MenuTopicManager* a_topics, StopScene a_stop)
		{
			Closed     closed;
			const auto speaker = a_topics->speaker.get();
			const bool live = speaker && !speaker->IsDeleted();
			if (a_topics->menuOpen && live) {
				SpeakerShutMenu(a_topics, nullptr, PlayerScene(), true);  // no actor: the manager's speaker, as the engine's own ends pass it
				// It ended the conversation only if menuOpen went: it does nothing when the speaker does not resolve.
				closed.engineWay = !a_topics->menuOpen;
				endedEngineWay += closed.engineWay ? 1 : 0;
			}
			if (live && !closed.engineWay) {
				speaker->SetDialoguewithPlayer(false, false, nullptr);
			}
			const auto scene = PlayerScene();
			if (scene && (a_stop == StopScene::kPlayers || (a_stop == StopScene::kSpeakers && live && speaker->GetCurrentScene() == scene))) {
				Papyrus::CallMethod(scene, "Scene", "Stop", true);
				closed.sceneStopped = true;
			}
			if (!closed.engineWay) {
				ResetMenu(a_topics);
			}
			if (const auto queue = RE::UIMessageQueue::GetSingleton()) {
				queue->AddMessage(RE::DialogueMenu::MENU_NAME, RE::UI_MESSAGE_TYPE::kHide);
			}
			return closed;
		}

		// The stall guard (StalledDialogue.h), every frame: the one place that decides a conversation is stuck. True when it
		// ended the conversation this frame.
		bool WatchStall(RE::MenuTopicManager* a_topics, Clock::time_point a_now)
		{
			const bool menu = OpenMenus::Open(OpenMenus::Menu::kDialogue);
			// Out of a session, or in the game's opening, the game's conversations are its own: nothing is watched.
			if (!(menu || InDialogue()) || NpcSync::LocalPlayer() == 0 || Story::InOpening()) {
				stall.Update({}, a_now);
				return false;
			}
			using enum OpenMenus::Menu;
			const bool stopping = OpenMenus::AnyOpen({ kBarter, kContainer, kPause, kConsole, kPipboy, kSleepWait, kSitWait, kLevelUp, kCaravan, kTerminal, kTerminalHolotape, kHolotape, kExamine,
				kCooking, kPowerArmorMod, kRobotMod, kLockpicking, kMessageBox, kBook, kLooks, kMultiplayer });
			const bool paused = StalledDialogue::Paused(Hud::LoadingScreenUp() || !Hud::IsSettled(), stopping, GameStop::MenuMode(), menu);
			const auto speaker = a_topics->speaker.get();
			const auto actor = speaker ? speaker->As<RE::Actor>() : nullptr;
			const auto scene = PlayerScene();
			const auto speakerId = speaker ? speaker->GetFormID() : 0;
			const auto runner = RunnerElsewhere(speaker.get());
			const auto people = paused ? People{} : LookAtPeople(speaker.get(), scene);  // nothing of the world looked at under a loading screen
			// Not the session's scene: only a friend's stages end that one here (SceneHold).
			const bool sceneForeign = scene && scene->GetFormID() != QuestSync::SessionScene() && (people.sceneElsewhere || ForeignScene::IsForeign(SceneNow(a_now)));
			const auto camera = RE::PlayerCamera::GetSingleton();
			const bool lookedAway = StalledDialogue::LookedAway(a_topics->menuOpen, a_topics->overSceneActor, a_topics->needEnterDialogueAction, a_topics->buttonShowTimer, a_topics->showHelpButton,
				camera && camera->QCameraEquals(RE::CameraStates::kDialogue), PlayerDialogueActions(scene).second > 0);
			const bool anothers = runner != 0 || (actor && Puppets::IsPuppet(actor)) || sceneForeign;
			const auto step = stall.Update({
											   .open = true,
											   .allowInput = a_topics->allowInput,
											   .talking = people.talking,
											   .line = people.line,
											   .speaker = speakerId,
											   .scene = scene ? scene->GetFormID() : 0,
											   .phase = scene ? scene->currentActivePhase : 0,
											   .foreign = anothers,
											   .sceneForeign = sceneForeign,
											   .pressed = speakerId != 0 && speakerId == activatedRef && a_now - activatedAt < ForeignScene::ACTIVATION,
											   .paused = paused,
											   .lookedAway = lookedAway,
										   },
				a_now);
			if (!stall.GaveUp()) {
				stallGaveUpReported = false;
			} else if (!stallGaveUpReported) {
				stallGaveUpReported = true;
				REX::ERROR("Dialogue: our player is still held in a conversation with no way to answer after {} ends (speaker {:08X}, runner {}, scene {:08X}): {}. As it stands: {}",
					StalledDialogue::MAX_ENDS, speakerId, runner, scene ? scene->GetFormID() : 0,
					anothers ? "another game's, so it is ended again now and then" : "our own game's, so nothing more is tried (`dialogue reset` ends it by hand)", Gates(a_topics, scene));
			}
			if (step == StalledDialogue::Step::kWait) {
				return false;
			}
			const auto quest = scene && scene->parentQuest ? scene->parentQuest->GetFormID() : 0;
			const auto phase = scene ? scene->currentActivePhase : 0;
			const auto gates = Gates(a_topics, scene);  // before the end changes them
			const bool stop = step == StalledDialogue::Step::kEndAndStop;
			if (stop && quest) {
				guard.Stopped(quest, a_now);  // a stage the stopped scene's end sets is not our player's progress
			}
			const auto closed = Close(a_topics, stop ? StopScene::kPlayers : StopScene::kNone);
			stallScenesStopped += closed.sceneStopped ? 1 : 0;
			REX::WARN("Dialogue: ended a conversation that held our player with input off and nothing moving for {:.0f} s: speaker {:08X} (runner {}{}), scene {:08X} phase {} of quest {:08X}; {}{} (end {} of this scene, {} in all). As it stood: {}",
				std::chrono::duration<float>(stall.Waited()).count(), speakerId, runner, anothers ? ", another game's" : "", scene ? scene->GetFormID() : 0, phase, quest,
				closed.engineWay ? "ended the game's way" : "the game's end did not take: reset", closed.sceneStopped ? ", and its scene stopped" : "", stall.Ends(), stall.Total(), gates);
			return true;
		}
	}

	RE::MenuTopicManager* TopicManager()
	{
		static REL::Relocation<RE::MenuTopicManager**> singleton{ TOPIC_MANAGER };
		const auto manager = *singleton;
		if (!manager) {
			return nullptr;
		}
		// It must be what it is taken for: an ID naming another object is how the conversation was
		// misread before.
		static const auto vtable = RE::VTABLE::MenuTopicManager[0].address();
		if (*reinterpret_cast<const std::uintptr_t*>(manager) != vtable) {
			if (!wrongManagerReported) {
				wrongManagerReported = true;
				REX::ERROR("Dialogue: ID {} is not the MenuTopicManager in this game version; conversations are left alone", TOPIC_MANAGER.id());
			}
			return nullptr;
		}
		return manager;
	}

	void OnActivated(std::uint32_t a_ref)
	{
		activatedRef = a_ref;
		activatedAt = Clock::now();
		if (const auto scene = PlayerScene()) {
			const auto actor = SaveGuard::LookUp<RE::Actor>(a_ref);
			if (actor && !actor->IsDead(false) && !Puppets::IsPuppet(actor) && actor->GetCurrentScene() != scene) {
				left.Pressed(a_ref, activatedAt);
			}
		}
	}

	bool ForeignTalk()
	{
		const auto& facts = SceneNow(Clock::now());
		return facts.menu && ForeignScene::IsForeign(facts);
	}

	bool Holds(RE::TESObjectREFR* a_ref)
	{
		return HoldOf(a_ref) != Hold::kNone;
	}

	bool HoldsForClaim(RE::TESObjectREFR* a_ref)
	{
		switch (HoldOf(a_ref)) {
		case Hold::kSpeaker:
			return true;
		case Hold::kScene:
			{
				const auto now = Clock::now();
				const auto player = RE::PlayerCharacter::GetSingleton();
				if (const auto actor = a_ref->As<RE::Actor>(); actor && player && !OpenMenus::Open(OpenMenus::Menu::kDialogue) && NpcSync::Owner(NpcSync::SessionId(actor->GetFormID())) == NpcSync::LocalPlayer() &&
					QuestSync::SharesHere(actor->GetCurrentScene() ? actor->GetCurrentScene()->parentQuest : nullptr) &&
					ForeignScene::YieldsTo(actor->data.location.GetDistance(player->data.location), NearestFriend(actor))) {
					return false;  // a friend stands by it: the talk is theirs to have (ForeignScene.h)
				}
				if (sceneClaim.KeepsClaim(now)) {
					return true;
				}
				if (sceneClaim.FirstCapped(now)) {
					++sceneClaimsCapped;
					REX::INFO("Dialogue: our player has been in scene {:08X} {} s with no dialogue menu: its NPCs ({:08X} first) are no longer claimed for it ({} such so far)",
						sceneClaim.Scene(), std::chrono::duration_cast<std::chrono::seconds>(SceneClaim::CLAIM_FOR).count(), a_ref->GetFormID(), sceneClaimsCapped);
				}
				return false;
			}
		case Hold::kNone:
			break;
		}
		return false;
	}

	Hold HoldOf(RE::TESObjectREFR* a_ref)
	{
		if (!a_ref) {
			return Hold::kNone;
		}
		if (const auto topics = TopicManager(); topics && topics->menuOpen && topics->speaker.get().get() == a_ref) {
			// Not the speaker of a menu another game's scene opened here: it is not our conversation (ForeignScene.h).
			return ForeignScene::IsForeign(SceneNow(Clock::now())) ? Hold::kNone : Hold::kSpeaker;
		}
		// Not a scene a friend's stage started here (Codsworth's search, from his talk's stage): the friend is
		// playing it, and its people are theirs to run; claimed for it, Codsworth would be taken from the friend
		// mid-search. The friend's later stages end it here.
		const auto scene = PlayerScene();
		if (!scene || (scene->GetFormID() == QuestSync::SessionScene() && !SceneNow(Clock::now()).oursToPlay) || a_ref->GetCurrentScene() != scene) {
			return Hold::kNone;
		}
		// Not a scene another game's NPCs play, which is stopped here and whose NPCs stay theirs (ForeignScene.h).
		return ForeignScene::IsForeign(SceneNow(Clock::now())) ? Hold::kNone : Hold::kScene;
	}

	bool StageHeldBack(std::uint32_t a_quest, std::optional<std::chrono::steady_clock::time_point> a_remote)
	{
		return guard.Holds(a_quest, Clock::now(), a_remote);
	}

	void Removed(std::uint32_t a_id, RE::TESObjectREFR* a_ref)
	{
		const auto scene = a_ref ? a_ref->GetCurrentScene() : nullptr;
		watch.Removed(a_id, scene ? scene->GetFormID() : 0, Clock::now());
	}

	void Frame()
	{
		StopForeignScene();
		StopLeftScene();
		const auto playerScene = PlayerScene();  // how long it keeps a claim on its NPCs (HoldsForClaim)
		sceneClaim.Frame(playerScene ? playerScene->GetFormID() : 0, OpenMenus::Open(OpenMenus::Menu::kDialogue), Clock::now());
		const auto topics = TopicManager();
		// A conversation that holds our player with no way to answer or leave, and nothing moving, is ended (StalledDialogue.h).
		if (topics && WatchStall(topics, Clock::now())) {
			return;
		}
		// Out of dialogue, as the player nearly always is, nothing more is looked at.
		if (!topics || !InDialogue()) {
			Forget();
			return;
		}
		const auto now = Clock::now();
		const auto speaker = topics->speaker.get();
		const auto scene = PlayerScene();
		const bool menu = OpenMenus::Open(OpenMenus::Menu::kDialogue);
		const bool loading = Hud::LoadingScreenUp();
		// Only a conversation the plugin itself left without its speaker is ended (StrandedDialogue): one
		// the game left open is the game's, and so is a scene of its own the player is in.
		const bool due = watch.Due({
										.open = topics->menuOpen,
										.speaker = speaker ? speaker->GetFormID() : 0,
										.speakerGone = !speaker || speaker->IsDeleted() || speaker->IsDisabled(),
										.talking = menu,
										.scene = scene ? scene->GetFormID() : 0,
										.loading = loading,
									},
			now);
		// A loading screen is no part of the wait (it can last longer): it starts over once the screen is gone.
		if (loading) {
			heldSince = {};
			return;
		}
		ReportHeld(topics, speaker.get(), menu, watch.Ours(), now);
		if (!due) {
			return;
		}
		const auto id = watch.Speaker();
		// The speaker's side first, as in the engine's own ending: it no longer talks with the player
		// (SpeakerShutMenu does this before its reset). A deleted one is left alone.
		if (speaker && !speaker->IsDeleted()) {
			speaker->SetDialoguewithPlayer(false, false, nullptr);
		}
		ResetMenu(topics);
		++ended;
		if (watch.Ends() == 1) {
			REX::INFO("Dialogue: ended a conversation left open without its speaker ({:08X}{}); the player had no weapons, Pip-Boy or workshop", id,
				speaker ? (speaker->IsDeleted() ? ", deleted" : ", disabled") : ", gone");
		} else if (watch.Ends() == 2) {
			REX::WARN("Dialogue: the conversation without a speaker is still open after ending it (menuOpen={} inDialogue={}); trying again every {} s",
				topics->menuOpen, RE::IsPlayerInDialogue(), std::chrono::duration_cast<std::chrono::seconds>(StrandedDialogue::GRACE).count());
		}
	}

	std::string End(bool a_forced)
	{
		const auto topics = TopicManager();
		if (!topics || !(InDialogue() || OpenMenus::Open(OpenMenus::Menu::kDialogue))) {
			return "no conversation";
		}
		if (!Hud::IsSettled()) {
			return "the UI is held";  // asked again
		}
		if (!a_forced) {
			return MenuInput::Tap(RE::DialogueMenu::MENU_NAME, "Cancel", MenuInput::TAB);
		}
		Close(topics, StopScene::kSpeakers);
		return {};
	}

	std::string ResetForTest(bool a_overScene)
	{
		const auto topics = TopicManager();
		if (!topics) {
			return "none";
		}
		const auto state = [&] {
			const auto speaker = topics->speaker.get();
			return std::format("menuOpen={} overSceneActor={} speaker={:08X} inDialogue={}", topics->menuOpen, topics->overSceneActor,
				speaker ? speaker->GetFormID() : 0, InDialogue());
		};
		const auto before = state();
		// The forced ending (End): the reset, and the menu hidden after it (the reset alone leaves a greeting's menu up). With no
		// conversation open, or the UI held, only the reset runs.
		if (const auto why = End(true); !why.empty()) {
			ResetMenu(topics);
		}
		if (a_overScene) {
			topics->overSceneActor = false;
		}
		REX::INFO("Dialogue: reset for a test{}: before {}, after {}", a_overScene ? " (overSceneActor cleared too)" : "", before, state());
		return "before " + before + "; after " + state();
	}

	std::string Describe()
	{
		const auto topics = TopicManager();
		// stalled: conversations ended for holding our player with input off and nothing moving (StalledDialogue.h)/their scenes
		// stopped too, and how long the open one has stood still (s). endedEngineWay: forced ends made through the game's own SpeakerShutMenu; sceneClaimsCapped: scenes whose claim on their NPCs ran out (SceneClaim.h).
		return std::format("dialogue: open={} ended={} foreignScenes={} playedHere={} stalled={}/{} stillFor={:.0f} endedEngineWay={} sceneClaimsCapped={} leftScenes={}/{} left[scene={:08X} whose={} menu={} by={:08X} paused={}]", topics && topics->menuOpen, ended,
			foreignStopped, playedHere, stall.Total(), stallScenesStopped, std::chrono::duration<float>(stall.Stalled()).count(), endedEngineWay, sceneClaimsCapped, leftStopped, leftReplayed,
			leftFacts.scene, std::to_underlying(leftFacts.whose), leftFacts.menu, leftFacts.people ? leftBy : 0, leftFacts.paused) +
		       (topics && topics->menuOpen ? " gates: " + Gates(topics, PlayerScene()) : "");
	}
}

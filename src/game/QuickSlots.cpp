#include "game/QuickSlots.h"

#include "game/HookChain.h"
#include "game/QuickSlotRules.h"

namespace QuickSlots
{
	namespace
	{
		// FavoritesManager::UseQuickkeyItem (+1047BA0) takes the Pip-Boy's entry for the slot and equips by its inventory handle
		// (the owner and the item's place in the list) and stack number, not by the item. Its two callers:
		constexpr REL::ID        USE_QUICKKEY{ 2248744 };
		constexpr REL::ID        HANDLE_EVENT{ 2248740 };  // +1047840: the slot's key
		constexpr std::ptrdiff_t HANDLE_EVENT_USES = 0x5B;
		constexpr REL::ID        MENU_CALL{ 2248766 };  // +1049F20: the favorites menu's pick
		constexpr std::ptrdiff_t MENU_CALL_USES = 0x68;
		constexpr std::uint32_t  SLOTS = 12;

		using UseFn = bool (*)(RE::FavoritesManager*, std::uint32_t);
		UseFn originalUse = nullptr;

		// The bag's stacks marked for a slot: "form xcount stack n". More than one, or none, is what to look for.
		std::string Marked(std::uint32_t a_slot)
		{
			const auto player = RE::PlayerCharacter::GetSingleton();
			const auto list = player ? player->inventoryList : nullptr;
			if (!list) {
				return "no bag";
			}
			std::string        out;
			RE::BSAutoReadLock l{ list->rwLock };
			for (std::size_t at = 0; at < list->data.size(); ++at) {
				const auto&   item = list->data[static_cast<std::uint32_t>(at)];
				std::uint32_t number = 0;
				for (auto stack = item.stackData.get(); stack && item.object; stack = stack->nextStack.get(), ++number) {
					const auto mark = stack->extra ? stack->extra->GetByType<RE::ExtraFavorite>() : nullptr;
					if (mark && mark->quickkeyIndex == static_cast<std::int8_t>(a_slot)) {
						out += std::format("{}{:08X} x{} (place {}, stack {}{})", out.empty() ? "" : ", ", item.object->GetFormID(), stack->count, at, number,
							stack->IsEquipped() ? ", in use" : "");
					}
				}
			}
			return out.empty() ? "nothing" : out;
		}

		struct Stack
		{
			RE::TESBoundObject*                       object = nullptr;
			std::uint32_t                             number = 0;
			RE::BSTSmartPointer<RE::TBO_InstanceData> data;
		};

		// What the Pip-Boy's entry for the slot names now, as UseQuickkeyItem reads it: the entry's "HandleID" (+18 the value),
		// then the bag's item for it.
		RE::TESBoundObject* Draws(RE::FavoritesManager* a_manager, std::uint32_t a_slot)
		{
			static REL::Relocation<std::byte* (*)(RE::FavoritesManager*, std::uint32_t)>     entryOf{ REL::ID(2248760) };  // +1049650
			static REL::Relocation<std::byte* (*)(std::byte*, const void*)>                  memberOf{ REL::ID(2224104) };  // +ADC350
			static REL::Relocation<const void*>                                              handleName{ REL::ID(4804565) };  // +328FFC8
			static REL::Relocation<RE::TESBoundObject* (*)(void*, const std::uint32_t*)>     objectOf{ REL::ID(2194011) };  // +347DD0
			static REL::Relocation<void**>                                                   inventory{ REL::ID(4796586) };  // BGSInventoryInterface*
			const auto entry = *inventory ? entryOf(a_manager, a_slot) : nullptr;
			const auto handle = entry ? memberOf(entry, reinterpret_cast<const void*>(handleName.address())) : nullptr;
			return handle ? objectOf(*inventory, reinterpret_cast<const std::uint32_t*>(handle + 0x18)) : nullptr;
		}

		// True when the slot was dealt with here: its number named something else than the weapon the player put in it.
		bool DrawnRight(RE::FavoritesManager* a_manager, std::uint32_t a_slot)
		{
			const auto player = RE::PlayerCharacter::GetSingleton();
			const auto list = player ? player->inventoryList : nullptr;
			const auto manager = RE::ActorEquipManager::GetSingleton();
			const auto draws = list && manager ? Draws(a_manager, a_slot) : nullptr;
			if (!draws) {
				return false;
			}
			std::vector<QuickSlotRules::Mark> marks;
			std::vector<Stack>                stacks;
			{
				RE::BSAutoReadLock l{ list->rwLock };
				for (auto& item : list->data) {
					std::uint32_t number = 0;
					for (auto stack = item.stackData.get(); stack && item.object; stack = stack->nextStack.get(), ++number) {
						const auto mark = stack->extra ? stack->extra->GetByType<RE::ExtraFavorite>() : nullptr;
						if (mark && mark->quickkeyIndex == static_cast<std::int8_t>(a_slot)) {
							const auto instance = stack->extra->GetByType<RE::ExtraInstanceData>();
							marks.push_back({ item.object->GetFormID(), stack->IsEquipped() });
							stacks.push_back({ item.object, number, instance ? instance->data : nullptr });
						}
					}
				}
			}
			const auto meant = a_manager->storedFavTypes[a_slot];
			const auto answer = QuickSlotRules::Decide(meant ? meant->GetFormID() : 0, draws->GetFormID(), marks);
			const auto weapon = answer.what != QuickSlotRules::Do::kGame ? stacks[answer.mark].object->As<RE::TESObjectWEAP>() : nullptr;
			if (!weapon) {
				return false;
			}
			bool done = true;
			if (answer.what == QuickSlotRules::Do::kEquip) {
				const auto&                 stack = stacks[answer.mark];
				const RE::BGSObjectInstance instance{ stack.object, stack.data.get() };
				const auto                  slot = weapon->weaponData.equipSlot ? weapon->weaponData.equipSlot : weapon->equipSlot;
				done = manager->EquipObject(player, instance, stack.number, 1, slot, true, false, true, false, false);
			}
			REX::INFO("QuickSlots: slot {}: the game was about to draw {:08X}, not {:08X} the player put there; {}", a_slot + 1, draws->GetFormID(), weapon->GetFormID(),
				answer.what == QuickSlotRules::Do::kNothing ? "in use already, left so" : done ? "drew that one" : "it was refused");
			return true;
		}

		bool UseHook(RE::FavoritesManager* a_manager, std::uint32_t a_slot)
		{
			std::string before;
			if (a_manager && a_slot < SLOTS) {
				const auto stored = a_manager->storedFavTypes[a_slot];
				before = std::format("meant for {:08X}, the bag has {} marked", stored ? stored->GetFormID() : 0, Marked(a_slot));
			}
			const bool used = (a_manager && a_slot < SLOTS && DrawnRight(a_manager, a_slot)) || originalUse(a_manager, a_slot);
			if (!before.empty()) {
				REX::INFO("QuickSlots: slot {} used: {}; the game {}; after it: {}", a_slot + 1, before, used ? "took it" : "refused", Marked(a_slot));
			}
			return used;
		}
	}

	bool Install()
	{
		const std::array sites{ HookChain::Site(HANDLE_EVENT.id(), HANDLE_EVENT_USES, USE_QUICKKEY.address()), HookChain::Site(MENU_CALL.id(), MENU_CALL_USES, USE_QUICKKEY.address()) };
		std::array<HookChain::Found, sites.size()> found{};
		for (std::size_t i = 0; i < sites.size(); ++i) {
			found[i] = HookChain::AtCall(sites[i], USE_QUICKKEY.address());
			if (!found[i].Chains() || found[i].function != found[0].function) {
				REX::WARN("QuickSlots: a quick slot's use is not where 1.11.240 has it (another plugin's patch?); quick slots are not logged");
				return false;
			}
		}
		auto& trampoline = REL::GetTrampoline();
		for (std::size_t i = 0; i < sites.size(); ++i) {
			HookChain::Note(found[i], "QuickSlots: a quick slot's use");
			if (const auto was = trampoline.write_call<5>(sites[i], &UseHook); !originalUse) {
				originalUse = reinterpret_cast<UseFn>(was);
			}
		}
		return true;
	}
}

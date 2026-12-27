#include "game/ShapeGuard.h"

#include "game/HookChain.h"

#include <array>
#include <atomic>

namespace ShapeGuard
{
	namespace
	{
		constexpr std::size_t SLOT = 5;
		constexpr REL::ID     DECODE{ 2278880 };

		using DecodeFn = void (*)(void*, std::uint16_t, std::uint64_t, void*, void*, void*, void*, void*, void*);
		DecodeFn                   original = nullptr;
		std::atomic<std::uint32_t> missing{ 0 };

		// Read only (the shape's material data at +20, null here): the engine then takes the body's own.
		alignas(16) std::array<std::byte, 0x40> noShape{};

		// On Havok's worker threads.
		void Decode(void* a_this, std::uint16_t a_part, std::uint64_t a_kind, void* a_body, void* a_where, void* a_shape, void* a_7, void* a_parent, void* a_out)
		{
			if (!a_shape) {
				missing.fetch_add(1, std::memory_order_relaxed);
				a_shape = noShape.data();
			}
			original(a_this, a_part, a_kind, a_body, a_where, a_shape, a_7, a_parent, a_out);
		}
	}

	void Install()
	{
		REL::Relocation<std::uintptr_t> vtable{ RE::VTABLE::hknpBSShapeCodec[0] };
		const auto                      slot = vtable.address() + sizeof(void*) * SLOT;
		if (!HookChain::Note(HookChain::AtSlot(*reinterpret_cast<const std::uintptr_t*>(slot), DECODE.address()), "ShapeGuard: the surface look-up")) {
			REX::WARN("ShapeGuard: the surface look-up is not where 1.11.240 has it; left alone");
			return;
		}
		original = reinterpret_cast<DecodeFn>(vtable.write_vfunc(SLOT, &Decode));
	}

	std::string Describe()
	{
		return std::format("shapeGuard on={} missing={}", original != nullptr, missing.load(std::memory_order_relaxed));
	}
}

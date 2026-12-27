#pragma once

#include "game/WorkshopMove.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <vector>

// Which copies of friends' building the paths of NPCs know of. The engine cuts a workshop piece into the settlement's
// navmesh, and lays the piece's own (a floor's, a stair's) over it, only for a piece linked to its workbench
// (TESObjectREFR::UpdateDynamicNavmesh, +519A10, ID 2201206, by +3823D0). A copy is linked to none, so that it counts for
// nothing in our settlement: an NPC our game ran walked into a friend's wall and stayed walking there, for every player
// to see, where the game that had built the wall sent the same NPC round it (two games, five junk walls across a road).
//
// So each copy is told to the paths as it comes to stand here, again as it is moved, and taken off them as it goes or
// its cell unloads. The engine's side is WorkshopSync's; this is the book of what was told.
//
// Kept free of the game so it can be tested.
namespace CopyPaths
{
	inline constexpr std::size_t PER_LOOK = 64;  // the most told in one look: a settlement comes in over a few of them

	class Book
	{
	public:
		void Begin()
		{
			++look;
			told = 0;
		}

		// A copy standing here with its 3D, in a loaded cell. True: tell the engine of it now (Told, once it is).
		[[nodiscard]] bool Stands(std::uint32_t a_id, const WorkshopMove::Transform& a_at)
		{
			const auto it = pieces.find(a_id);
			if (it != pieces.end()) {
				it->second.look = look;
				if (WorkshopMove::Same(it->second.at, a_at)) {
					return false;
				}
			}
			return told < PER_LOOK;
		}

		// a_ours: the engine has it on our word alone, so it is ours to take off (not a piece of the world a friend moved).
		void Told(std::uint32_t a_id, const WorkshopMove::Transform& a_at, bool a_ours)
		{
			++told;
			pieces.insert_or_assign(a_id, Piece{ a_at, look, a_ours });
		}

		// The ones told that no longer stood here at this look: to be taken off.
		[[nodiscard]] std::vector<std::uint32_t> End()
		{
			return Take([this](const Piece& a_piece) { return a_piece.look != look; });
		}

		// Every one, as the world goes or the session ends.
		[[nodiscard]] std::vector<std::uint32_t> TakeAll()
		{
			return Take([](const Piece&) { return true; });
		}

		void Clear() { pieces.clear(); }
		[[nodiscard]] std::size_t Size() const { return pieces.size(); }

	private:
		struct Piece
		{
			WorkshopMove::Transform at;
			std::uint64_t           look = 0;
			bool                    ours = true;
		};

		template <class Pick>
		std::vector<std::uint32_t> Take(Pick a_pick)
		{
			std::vector<std::uint32_t> gone;
			std::erase_if(pieces, [&](const auto& a_entry) {
				if (!a_pick(a_entry.second)) {
					return false;
				}
				if (a_entry.second.ours) {
					gone.push_back(a_entry.first);
				}
				return true;
			});
			return gone;
		}

		std::map<std::uint32_t, Piece> pieces;
		std::uint64_t                  look = 0;
		std::size_t                    told = 0;
	};
}

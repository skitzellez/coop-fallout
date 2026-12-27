// Which copies of friends' building the paths of NPCs know of (CopyPaths.h): told as they come to stand, again as they
// move, and taken off as they go.

#include "Test.h"

#include "game/CopyPaths.h"

namespace
{
	constexpr std::uint32_t WALL = 0xFF000E10;
	constexpr std::uint32_t BED = 0xFF000E11;

	WorkshopMove::Transform At(float a_x)
	{
		return { { a_x, 0.0f, 0.0f } };
	}

	// One look at which the pieces stand; how many were told.
	std::size_t Look(CopyPaths::Book& a_book, std::initializer_list<std::pair<std::uint32_t, float>> a_standing, std::vector<std::uint32_t>& a_gone, bool a_ours = true)
	{
		std::size_t told = 0;
		a_book.Begin();
		for (const auto& [id, x] : a_standing) {
			if (a_book.Stands(id, At(x))) {
				a_book.Told(id, At(x), a_ours);
				++told;
			}
		}
		a_gone = a_book.End();
		return told;
	}
}

TEST("copy paths: a copy is told once, again when it is moved, and taken off when it no longer stands here")
{
	CopyPaths::Book            book;
	std::vector<std::uint32_t> gone;
	CHECK(Look(book, { { WALL, 0.0f }, { BED, 500.0f } }, gone) == 2);
	CHECK(Look(book, { { WALL, 0.0f }, { BED, 500.0f } }, gone) == 0);
	CHECK(gone.empty());
	CHECK(Look(book, { { WALL, 200.0f }, { BED, 500.0f } }, gone) == 1);
	CHECK(gone.empty());
	CHECK(Look(book, { { BED, 500.0f } }, gone) == 0);
	CHECK(gone == std::vector<std::uint32_t>{ WALL });
	CHECK(Look(book, { { WALL, 200.0f }, { BED, 500.0f } }, gone) == 1);  // its cell loaded again
	CHECK(book.TakeAll().size() == 2);
	CHECK(book.Size() == 0);
}

TEST("copy paths: a piece of the world a friend moved is told, and never taken off by us: the engine has it on its link")
{
	CopyPaths::Book            book;
	std::vector<std::uint32_t> gone;
	CHECK(Look(book, { { BED, 0.0f } }, gone, false) == 1);
	CHECK(Look(book, {}, gone) == 0);
	CHECK(gone.empty());
	CHECK(book.Size() == 0);
}

TEST("copy paths: a whole settlement comes in over a few looks, and what still waits is not taken for gone")
{
	CopyPaths::Book book;
	std::size_t     told = 0;
	for (int look = 0; look < 3; ++look) {
		book.Begin();
		for (std::uint32_t i = 0; i < CopyPaths::PER_LOOK * 2 + 10; ++i) {
			if (book.Stands(0xFF000000 + i, At(static_cast<float>(i)))) {
				book.Told(0xFF000000 + i, At(static_cast<float>(i)), true);
				++told;
			}
		}
		CHECK(book.End().empty());
	}
	CHECK(told == CopyPaths::PER_LOOK * 2 + 10);
}

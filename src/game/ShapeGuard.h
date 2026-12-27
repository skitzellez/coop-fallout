#pragma once

#include <string>

// The game crashed in a physics worker (2026-12-26, a host's game while a friend built sleeping bags beside them):
// hknpBSShapeCodec's look-up of what a hit surface is made of (+18C4760, ID 2278880, its vtable's slot 5) reads the hit
// part's shape without asking whether there is one (+18C4775, a null + 0x20). It has an answer for a shape that says
// nothing of its material: a null one now gets the same. Why the part was gone is not known.
namespace ShapeGuard
{
	// At plugin load.
	void Install();

	[[nodiscard]] std::string Describe();
}

#pragma once

#include "game/SkyRules.h"

// The northern lights, the rainbow, the halo round the sun and the far tornado: models of our own (dist/data/Meshes/Sky) the
// engine shows for the weathers that name them (TESWeather::aurora; its update is +6BEAF0), turned and moved here.
namespace SkyShow
{
	// Whether the show's model is installed.
	[[nodiscard]] bool Has(SkyRules::Shows a_show);

	// Every frame in a session, in every player's game. a_days: the session's days (the host's), so it is alike in every game.
	void Frame(double a_days);

	[[nodiscard]] std::string Describe();
}

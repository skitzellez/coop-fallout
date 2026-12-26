#pragma once

// Snow (SnowRules.h): makes the three snow weathers as the game's data is ready.
namespace Snow
{
	void OnDataReady();

	// The host's weather, once a second in a session: what sWeather picks, or snow now and then (sSnow). a_leads: our sky is
	// the one the others follow. Main thread.
	void Frame(bool a_leads);

	// The session is over: a weather of ours is let go, and the game picks its own.
	void Reset();

	// Whether the weather is one of our picks now (Frame, as the host): then it is the whole land's (WeatherFollow::WHOLE_LAND).
	[[nodiscard]] bool Leads();

	[[nodiscard]] std::string Describe();
}

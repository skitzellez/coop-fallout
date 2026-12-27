#include "Test.h"

#include "ConfigRead.h"
#include "game/DownRules.h"
#include "game/TownRules.h"

#include <chrono>
#include <format>
#include <optional>
#include <string>
#include <string_view>

using namespace std::chrono_literals;

namespace
{
	std::string_view Picked(std::string_view a_choice, std::optional<TownRules::Point> a_from, bool a_all)
	{
		const auto town = TownRules::Pick(a_choice, a_from, [&](const TownRules::Town&) { return a_all; });
		return town ? town->key : std::string_view{ "none" };
	}
}

TEST("towns: the nearest found, one by name, Sanctuary when nothing else is found, and none when off")
{
	const TownRules::Point corvega{ -26000.0f, 60000.0f }, fens{ -10000.0f, -25000.0f }, harbor{ 24000.0f, -12000.0f }, charlestown{ 19000.0f, 15000.0f };
	CHECK(Picked("nearest", TownRules::Point{ -75000.0f, 80000.0f }, true) == "sanctuary");
	CHECK(Picked("nearest", fens, true) == "diamondcity");
	CHECK(Picked("nearest", harbor, true) == "goodneighbor");
	CHECK(Picked("nearest", charlestown, true) == "bunkerhill");
	CHECK(Picked("nearest", fens, false) == "sanctuary");
	CHECK(Picked("nearest", std::nullopt, true) == "sanctuary");
	CHECK(Picked("goodneighbor", corvega, true) == "goodneighbor");
	CHECK(Picked("goodneighbor", corvega, false) == "sanctuary");
	CHECK(Picked("sanctuary", harbor, true) == "sanctuary");
	CHECK(Picked("off", harbor, true) == "none");
	CHECK(TownRules::OnMap(TownRules::DIAMOND_CITY, {})->x == -13664.0f);
	CHECK(!TownRules::OnMap(0x0A7FF4, {}));
}

TEST("towns: given up, they get up, travel once up, and it is over once there; knocked down on the way, up again")
{
	using Step = TownRules::Trip::Step;
	auto            now = TownRules::Clock::time_point{ 1000s };
	TownRules::Trip trip;
	CHECK(trip.Update({ .down = true }, now) == Step::kNone);
	trip.Begin(TownRules::TOWNS[0], now);
	CHECK(trip.Update({ .down = true, .paused = true }, now) == Step::kNone);
	CHECK(trip.Update({ .down = true }, now) == Step::kGetUp);
	CHECK(trip.Update({}, now) == Step::kNone);  // getting up
	CHECK(trip.Update({ .up = true }, now) == Step::kGo);
	CHECK(trip.Update({ .up = true }, now + 500ms) == Step::kNone);  // refused: asked again after a moment
	CHECK(trip.Update({ .up = true }, now + 1s) == Step::kGo);
	trip.Went();
	CHECK(trip.Update({ .up = true, .travelling = true }, now + 2s) == Step::kNone);
	CHECK(trip.Update({ .down = true, .travelling = true }, now + 3s) == Step::kGetUp);
	CHECK(trip.Update({ .up = true }, now + 6s) == Step::kGo);
	trip.Went();
	CHECK(trip.Update({ .up = true }, now + 7s) == Step::kThere);
	CHECK(!trip.To());
	trip.Begin(TownRules::TOWNS[0], now);
	CHECK(trip.Update({ .up = true }, now + 61s) == Step::kStuck);
	CHECK(!trip.To());
}

TEST("towns: giving up while down, or later while watching, goes to the town with no death; without a town it watches")
{
	for (const bool town : { true, false }) {
		for (const auto waited : { 3s, 60s }) {
			if (town && waited > DownRules::BLEEDOUT_TIME) {
				continue;  // their time took them there already (the next test)
			}
			auto             now = DownRules::Clock::time_point{ 1000s };
			DownRules::Self  self;
			DownRules::Facts facts{ .enabled = true, .townWaits = town };
			self.SetRules({ .groupRestart = true, .comesBack = true });
			const auto frame = [&] {
				now += 100ms;
				const auto step = self.Frame(facts, now);
				facts.essential = step.essential.value_or(facts.essential);
				CHECK(!step.kill);
				return step;
			};
			frame();
			facts.down = true;
			for (const auto end = now + waited; now < end;) {
				CHECK(!frame().toTown);
			}
			self.GiveUp();
			const auto step = frame();
			CHECK(step.toTown == town);
			CHECK(step.watch == !town);
			if (town) {
				REQUIRE(self.ComeBack(false, now));
				CHECK(!self.WaitsForHelp());
				CHECK(frame().standUp);
			}
		}
	}
}

TEST("towns: nobody helps in time, and they wake up in the town with no key held; with everybody down the group's start comes first")
{
	for (const bool everybody : { false, true }) {
		auto             now = DownRules::Clock::time_point{ 1000s };
		DownRules::Self  self;
		DownRules::Facts facts{ .enabled = true, .startMayCome = true, .townWaits = true };
		self.SetRules({ .groupRestart = true, .comesBack = true });
		const auto frame = [&] {
			now += 100ms;
			const auto step = self.Frame(facts, now);
			facts.essential = step.essential.value_or(facts.essential);
			CHECK(!step.kill);
			CHECK(!step.watch);
			return step;
		};
		frame();
		facts.down = true;
		frame();
		const auto down = now;
		while (now < down + DownRules::BLEEDOUT_TIME - 200ms) {
			CHECK(!frame().toTown);
		}
		facts.nobodyLeft = everybody;
		frame();
		frame();
		const auto step = frame();
		CHECK(step.toTown == !everybody);
		CHECK(self.MayStartAgain(1) == everybody);
		if (!everybody) {
			REQUIRE(self.ComeBack(false, now));
			CHECK(!self.WaitsForHelp());
			CHECK(frame().standUp);
		}
	}
}

TEST("towns: sGiveUpTown takes the towns, nearest and off, and a wrong one changes nothing")
{
	Config::Settings settings;
	const auto read = [&](std::string_view a_text) { Config::Read(std::string{ a_text }, settings, [](bool, const std::string&) {}); };
	CHECK(settings.giveUpTown == "nearest");
	for (const auto choice : { "diamondcity", "off", "sanctuary" }) {
		read(std::format("sGiveUpTown = {}\n", choice));
		CHECK(settings.giveUpTown == choice);
	}
	read("sGiveUpTown = megaton\n");
	CHECK(settings.giveUpTown == "sanctuary");
}

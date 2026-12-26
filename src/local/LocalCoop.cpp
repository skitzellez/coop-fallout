// Copyright (c) 2026 Skitzelles - part of COOP Fallout, a fork of F4Multiplayer (github.com/Jolley71717/F4Multiplayer).
// GPL-3.0-or-later with the Modding and Linking exceptions; see LICENSE and EXCEPTIONS.

#include "local/LocalCoop.h"

#include <Windows.h>
#include <SetupAPI.h>
#include <ShlObj.h>
#include <Xinput.h>
#include <hidsdi.h>

// wingdi.h defines ERROR, which collides with REX::ERROR.
#undef ERROR

namespace LocalCoop
{
	namespace
	{
		using Clock = std::chrono::steady_clock;

		using GetStateFn = DWORD(WINAPI*)(DWORD, XINPUT_STATE*);
		using SetStateFn = DWORD(WINAPI*)(DWORD, XINPUT_VIBRATION*);

		int  player = -1;
		bool allowPad = true;
		bool useXbox = true;         // real XInput controllers
		bool usePlayStation = true;  // DualSense / DualShock 4 over HID

		// The game talks to XINPUT1_3.dll. Real Xbox controllers are read through the system's
		// xinput1_4.dll instead, which the detour below leaves alone.
		GetStateFn realGetState = nullptr;
		SetStateFn realSetState = nullptr;

		std::mutex        padLock;
		XINPUT_GAMEPAD    virtualPad{};
		Clock::time_point virtualUntil{};
		XINPUT_GAMEPAD    hidPad{};
		Clock::time_point hidSeen{};
		std::string       hidName;
		std::atomic<DWORD> packet{ 0 };
		std::atomic<DWORD> realIndex{ 0 };
		std::atomic<std::uint64_t> polls{ 0 };

		// --- PlayStation controllers (DualSense, DualShock 4): Windows shows them as plain HID
		// gamepads, which XInput (and so the game) cannot see. A background thread reads them and
		// the detour hands the game an Xbox-style state.

		constexpr USHORT SONY = 0x054C;

		bool IsDualSense(USHORT a_pid) { return a_pid == 0x0CE6 || a_pid == 0x0DF2; }
		bool IsDualShock4(USHORT a_pid) { return a_pid == 0x05C4 || a_pid == 0x09CC || a_pid == 0x0BA0; }

		SHORT Stick(std::uint8_t a_raw, bool a_invert)
		{
			int v = (static_cast<int>(a_raw) - 128) * 258;
			if (a_invert) {
				v = -v;
			}
			return static_cast<SHORT>(std::clamp(v, -32768, 32767));
		}

		// Byte positions of the sticks, triggers and the two button bytes in an input report.
		struct Layout
		{
			int lx, l2, r2, buttons;
		};

		std::optional<Layout> FindLayout(USHORT a_pid, USHORT a_deviceReportSize, const std::uint8_t* a_report, DWORD a_size)
		{
			if (IsDualSense(a_pid)) {
				if (a_report[0] == 0x31 && a_size >= 12) {
					return Layout{ 2, 6, 7, 9 };  // Bluetooth, full report
				}
				if (a_report[0] == 0x01 && a_deviceReportSize == 64 && a_size >= 64) {
					return Layout{ 1, 5, 6, 8 };  // USB
				}
				if (a_report[0] == 0x01 && a_size >= 10) {
					return Layout{ 1, 8, 9, 5 };  // Bluetooth, simple report (the default until the full one is asked for)
				}
			} else if (IsDualShock4(a_pid)) {
				if (a_report[0] == 0x11 && a_size >= 12) {
					return Layout{ 3, 10, 11, 7 };  // Bluetooth
				}
				if (a_report[0] == 0x01 && a_size >= 10) {
					return Layout{ 1, 8, 9, 5 };  // USB
				}
			}
			return std::nullopt;
		}

		XINPUT_GAMEPAD Translate(const Layout& a_layout, const std::uint8_t* a_report)
		{
			XINPUT_GAMEPAD pad{};
			pad.sThumbLX = Stick(a_report[a_layout.lx], false);
			pad.sThumbLY = Stick(a_report[a_layout.lx + 1], true);
			pad.sThumbRX = Stick(a_report[a_layout.lx + 2], false);
			pad.sThumbRY = Stick(a_report[a_layout.lx + 3], true);
			pad.bLeftTrigger = a_report[a_layout.l2];
			pad.bRightTrigger = a_report[a_layout.r2];

			const auto face = a_report[a_layout.buttons];
			const auto other = a_report[a_layout.buttons + 1];
			static constexpr WORD HAT[8] = {
				XINPUT_GAMEPAD_DPAD_UP,
				XINPUT_GAMEPAD_DPAD_UP | XINPUT_GAMEPAD_DPAD_RIGHT,
				XINPUT_GAMEPAD_DPAD_RIGHT,
				XINPUT_GAMEPAD_DPAD_RIGHT | XINPUT_GAMEPAD_DPAD_DOWN,
				XINPUT_GAMEPAD_DPAD_DOWN,
				XINPUT_GAMEPAD_DPAD_DOWN | XINPUT_GAMEPAD_DPAD_LEFT,
				XINPUT_GAMEPAD_DPAD_LEFT,
				XINPUT_GAMEPAD_DPAD_LEFT | XINPUT_GAMEPAD_DPAD_UP,
			};
			WORD buttons = (face & 0x0F) < 8 ? HAT[face & 0x0F] : 0;
			buttons |= (face & 0x10) ? XINPUT_GAMEPAD_X : 0;                // square
			buttons |= (face & 0x20) ? XINPUT_GAMEPAD_A : 0;                // cross
			buttons |= (face & 0x40) ? XINPUT_GAMEPAD_B : 0;                // circle
			buttons |= (face & 0x80) ? XINPUT_GAMEPAD_Y : 0;                // triangle
			buttons |= (other & 0x01) ? XINPUT_GAMEPAD_LEFT_SHOULDER : 0;   // L1
			buttons |= (other & 0x02) ? XINPUT_GAMEPAD_RIGHT_SHOULDER : 0;  // R1
			buttons |= (other & 0x10) ? XINPUT_GAMEPAD_BACK : 0;            // create / share
			buttons |= (other & 0x20) ? XINPUT_GAMEPAD_START : 0;           // options
			buttons |= (other & 0x40) ? XINPUT_GAMEPAD_LEFT_THUMB : 0;      // L3
			buttons |= (other & 0x80) ? XINPUT_GAMEPAD_RIGHT_THUMB : 0;     // R3
			pad.wButtons = buttons;
			return pad;
		}

		struct HidPad
		{
			HANDLE handle = INVALID_HANDLE_VALUE;
			USHORT pid = 0;
			USHORT reportSize = 0;
		};

		HidPad OpenSonyPad()
		{
			GUID hidGuid;
			HidD_GetHidGuid(&hidGuid);
			const HDEVINFO devices = SetupDiGetClassDevsW(&hidGuid, nullptr, nullptr, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
			if (devices == INVALID_HANDLE_VALUE) {
				return {};
			}

			HidPad                   found;
			SP_DEVICE_INTERFACE_DATA iface{};
			iface.cbSize = sizeof(iface);
			for (DWORD i = 0; found.handle == INVALID_HANDLE_VALUE && SetupDiEnumDeviceInterfaces(devices, nullptr, &hidGuid, i, &iface); ++i) {
				DWORD needed = 0;
				SetupDiGetDeviceInterfaceDetailW(devices, &iface, nullptr, 0, &needed, nullptr);
				std::vector<std::uint8_t> buffer(needed);
				const auto detail = reinterpret_cast<SP_DEVICE_INTERFACE_DETAIL_DATA_W*>(buffer.data());
				detail->cbSize = sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W);
				if (!SetupDiGetDeviceInterfaceDetailW(devices, &iface, detail, needed, nullptr, nullptr)) {
					continue;
				}

				const HANDLE handle = CreateFileW(detail->DevicePath, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
					nullptr, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, nullptr);
				if (handle == INVALID_HANDLE_VALUE) {
					continue;
				}

				HIDD_ATTRIBUTES attributes{};
				attributes.Size = sizeof(attributes);
				PHIDP_PREPARSED_DATA parsed = nullptr;
				HIDP_CAPS            caps{};
				const bool           wanted = HidD_GetAttributes(handle, &attributes) && attributes.VendorID == SONY &&
				                              (IsDualSense(attributes.ProductID) || IsDualShock4(attributes.ProductID)) &&
				                              HidD_GetPreparsedData(handle, &parsed) && HidP_GetCaps(parsed, &caps) == HIDP_STATUS_SUCCESS &&
				                              caps.UsagePage == 1 && caps.Usage == 5;
				if (parsed) {
					HidD_FreePreparsedData(parsed);
				}
				if (wanted) {
					found = { handle, attributes.ProductID, caps.InputReportByteLength };
				} else {
					CloseHandle(handle);
				}
			}
			SetupDiDestroyDeviceInfoList(devices);
			return found;
		}

		void ReadSonyPads()
		{
			for (;;) {
				auto pad = OpenSonyPad();
				if (pad.handle == INVALID_HANDLE_VALUE) {
					std::this_thread::sleep_for(2s);
					continue;
				}
				REX::INFO("LocalCoop: reading {} controller ({} byte reports)", IsDualSense(pad.pid) ? "DualSense" : "DualShock 4", pad.reportSize);
				{
					std::scoped_lock lock{ padLock };
					hidName = IsDualSense(pad.pid) ? "DualSense" : "DualShock 4";
				}

				std::vector<std::uint8_t> report(std::max<USHORT>(pad.reportSize, 64));
				OVERLAPPED                overlapped{};
				overlapped.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
				for (;;) {
					ResetEvent(overlapped.hEvent);
					DWORD read = 0;
					if (!ReadFile(pad.handle, report.data(), static_cast<DWORD>(report.size()), &read, &overlapped)) {
						if (GetLastError() != ERROR_IO_PENDING) {
							break;
						}
						if (WaitForSingleObject(overlapped.hEvent, 3000) != WAIT_OBJECT_0) {
							CancelIo(pad.handle);
							// A controller that is switched on but idle still reports; silence means it's gone.
							if (!GetOverlappedResult(pad.handle, &overlapped, &read, TRUE)) {
								break;
							}
						} else if (!GetOverlappedResult(pad.handle, &overlapped, &read, FALSE)) {
							break;
						}
					}
					if (const auto layout = FindLayout(pad.pid, pad.reportSize, report.data(), read)) {
						const auto       state = Translate(*layout, report.data());
						std::scoped_lock lock{ padLock };
						if (std::memcmp(&state, &hidPad, sizeof(state)) != 0) {
							hidPad = state;
							++packet;
						}
						hidSeen = Clock::now();
					}
				}
				CloseHandle(overlapped.hEvent);
				CloseHandle(pad.handle);
				REX::INFO("LocalCoop: controller disconnected");
				{
					std::scoped_lock lock{ padLock };
					hidPad = {};
					hidSeen = {};
				}
				std::this_thread::sleep_for(1s);
			}
		}

		// --- what the game sees when it asks XInput for controller 0..3

		DWORD WINAPI GetState(DWORD a_index, XINPUT_STATE* a_state)
		{
			++polls;
			if (!a_state || a_index > 3) {
				return ERROR_BAD_ARGUMENTS;
			}
			if (!allowPad) {
				return ERROR_DEVICE_NOT_CONNECTED;  // this copy belongs to the keyboard and mouse player
			}

			const auto now = Clock::now();
			{
				std::scoped_lock lock{ padLock };
				if (now < virtualUntil) {
					if (a_index != 0) {
						return ERROR_DEVICE_NOT_CONNECTED;
					}
					a_state->dwPacketNumber = packet;
					a_state->Gamepad = virtualPad;
					return ERROR_SUCCESS;
				}
			}

			// The game reads controller 0; hand it whichever real controller is plugged in.
			if (useXbox && realGetState && a_index == 0) {
				for (DWORD i = 0; i < 4; ++i) {
					if (realGetState(i, a_state) == ERROR_SUCCESS) {
						realIndex = i;
						return ERROR_SUCCESS;
					}
				}
			}

			std::scoped_lock lock{ padLock };
			if (usePlayStation && a_index == 0 && hidSeen != Clock::time_point{} && now - hidSeen < 5s) {
				a_state->dwPacketNumber = packet;
				a_state->Gamepad = hidPad;
				return ERROR_SUCCESS;
			}
			// A PlayStation controller that is asleep or still pairing: keep reporting an idle
			// controller. If the game sees it unplugged it stops listening, and a controller that
			// wakes up later is not picked up at the title screen.
			if (usePlayStation && a_index == 0) {
				a_state->dwPacketNumber = packet;
				a_state->Gamepad = {};
				return ERROR_SUCCESS;
			}
			return ERROR_DEVICE_NOT_CONNECTED;
		}

		DWORD WINAPI SetState(DWORD a_index, XINPUT_VIBRATION* a_vibration)
		{
			if (!allowPad) {
				return ERROR_DEVICE_NOT_CONNECTED;
			}
			if (a_index != 0) {
				return ERROR_DEVICE_NOT_CONNECTED;
			}
			if (useXbox && realSetState) {
				realSetState(realIndex, a_vibration);
			}
			return ERROR_SUCCESS;
		}

		using GetCapsFn = DWORD(WINAPI*)(DWORD, DWORD, XINPUT_CAPABILITIES*);
		GetCapsFn                  realGetCaps = nullptr;
		std::atomic<std::uint64_t> capsPolls{ 0 };

		// The game only reads a controller it believes is plugged in.
		DWORD WINAPI GetCapabilities(DWORD a_index, DWORD a_flags, XINPUT_CAPABILITIES* a_caps)
		{
			++capsPolls;
			if (!a_caps || a_index > 3) {
				return ERROR_BAD_ARGUMENTS;
			}
			if (!allowPad) {
				return ERROR_DEVICE_NOT_CONNECTED;
			}
			if (a_index != 0) {
				return ERROR_DEVICE_NOT_CONNECTED;
			}
			if (useXbox && realGetCaps) {
				for (DWORD i = 0; i < 4; ++i) {
					if (realGetCaps(i, a_flags, a_caps) == ERROR_SUCCESS) {
						return ERROR_SUCCESS;
					}
				}
			}
			// Always "plugged in" otherwise, so a PlayStation controller that wakes up later just works.
			*a_caps = {};
			a_caps->Type = XINPUT_DEVTYPE_GAMEPAD;
			a_caps->SubType = XINPUT_DEVSUBTYPE_GAMEPAD;
			a_caps->Gamepad.wButtons = 0xF3FF;
			a_caps->Gamepad.bLeftTrigger = a_caps->Gamepad.bRightTrigger = 0xFF;
			a_caps->Gamepad.sThumbLX = a_caps->Gamepad.sThumbLY = a_caps->Gamepad.sThumbRX = a_caps->Gamepad.sThumbRY = -1;
			a_caps->Vibration.wLeftMotorSpeed = a_caps->Vibration.wRightMotorSpeed = 0xFFFF;
			return ERROR_SUCCESS;
		}

		bool Detour(void* a_target, void* a_destination)
		{
			// jmp qword ptr [rip+0]; <address>
			std::uint8_t patch[14] = { 0xFF, 0x25, 0x00, 0x00, 0x00, 0x00 };
			std::memcpy(patch + 6, &a_destination, sizeof(a_destination));

			DWORD old = 0;
			if (!VirtualProtect(a_target, sizeof(patch), PAGE_EXECUTE_READWRITE, &old)) {
				return false;
			}
			std::memcpy(a_target, patch, sizeof(patch));
			VirtualProtect(a_target, sizeof(patch), old, &old);
			FlushInstructionCache(GetCurrentProcess(), a_target, sizeof(patch));
			return true;
		}

		// A copy of the game in the background still has to play: it is told its own window is the
		// one in front whenever it asks.
		HWND WINAPI OwnWindowInFront()
		{
			static HWND window = nullptr;
			if (!window) {
				window = FindWindowExW(nullptr, nullptr, L"Fallout4", nullptr);
				DWORD pid = 0;
				while (window && (GetWindowThreadProcessId(window, &pid), pid != GetCurrentProcessId())) {
					window = FindWindowExW(nullptr, window, L"Fallout4", nullptr);
				}
			}
			return window ? window : GetForegroundWindow();
		}

		HWND WINAPI NoOtherGameWindow(LPCSTR a_class, LPCSTR a_title)
		{
			if (a_class && !IS_INTRESOURCE(a_class) && _stricmp(a_class, "Fallout4") == 0) {
				return nullptr;
			}
			return FindWindowA(a_class, a_title);
		}
	}

	int Player()
	{
		if (player < 0) {
			char       value[8]{};
			const auto length = GetEnvironmentVariableA("F4MP_PLAYER", value, sizeof(value));
			player = (length > 0 && length < sizeof(value)) ? std::clamp(std::atoi(value), 0, 8) : 0;
		}
		return player;
	}

	std::string Env(const char* a_name)
	{
		char       value[128]{};
		const auto length = GetEnvironmentVariableA(a_name, value, sizeof(value));
		return (length > 0 && length < sizeof(value)) ? std::string{ value, length } : std::string{};
	}

	std::string Suffix()
	{
		return Player() > 0 ? std::format("_p{}", Player()) : std::string{};
	}

	std::string Folder()
	{
		return Player() > 0 ? std::format("P{}", Player()) : std::string{};
	}

	void Install()
	{
		// Tell the launcher which process is which player.
		if (Player() > 0) {
			PWSTR docs = nullptr;
			if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Documents, 0, nullptr, &docs))) {
				std::ofstream file{ std::filesystem::path{ docs } / "My Games" / "Fallout4" / "F4SE" / std::format("F4Multiplayer{}.pid", Suffix()), std::ios::trunc };
				file << GetCurrentProcessId();
				CoTaskMemFree(docs);
			}
		}
		if (Player() == 0) {
			return;  // an ordinary game: nothing is touched
		}
		const auto input = Env("F4MP_INPUT");  // "keyboard": no controller reaches this copy
		const auto pad = Env("F4MP_PAD");      // "xbox" or "playstation"; else any
		allowPad = input != "keyboard";
		useXbox = pad != "playstation";
		usePlayStation = pad != "xbox";

		if (const auto system = LoadLibraryW(L"xinput1_4.dll")) {
			realGetState = reinterpret_cast<GetStateFn>(GetProcAddress(system, "XInputGetState"));
			realSetState = reinterpret_cast<SetStateFn>(GetProcAddress(system, "XInputSetState"));
			realGetCaps = reinterpret_cast<GetCapsFn>(GetProcAddress(system, "XInputGetCapabilities"));
		}

		const auto game = LoadLibraryW(L"XINPUT1_3.dll");
		const auto getState = game ? GetProcAddress(game, "XInputGetState") : nullptr;
		const auto setState = game ? GetProcAddress(game, "XInputSetState") : nullptr;
		// Ordinal 100 is the unnamed XInputGetStateEx (same layout, plus the guide button) some builds call.
		if (const auto getCaps = game ? GetProcAddress(game, "XInputGetCapabilities") : nullptr) {
			Detour(getCaps, &GetCapabilities);
		}
		if (const auto getStateEx = game ? GetProcAddress(game, reinterpret_cast<LPCSTR>(100)) : nullptr) {
			Detour(getStateEx, &GetState);
		}
		if (!getState || !setState || !Detour(getState, &GetState) || !Detour(setState, &SetState)) {
			REX::ERROR("LocalCoop: could not take over XINPUT1_3.dll; controller routing is off");
			return;
		}

		if (allowPad && usePlayStation) {
			std::thread(ReadSonyPads).detach();
		}

		REL::PatchIAT(&OwnWindowInFront, "USER32.dll", "GetForegroundWindow");
		// One game per player on this PC: the game's "am I already running?" look-up finds nothing.
		// (Started together, two games get past it by luck of timing; a game restarted while the
		// other runs - after a crash - would not.)
		REL::PatchIAT(&NoOtherGameWindow, "USER32.dll", "FindWindowA");

		REX::INFO("LocalCoop: player {}, input '{}', controller '{}'", Player(), input.empty() ? "both" : input, pad.empty() ? "any" : pad);
	}

	void UseOwnSaveFolder()
	{
		// F4MP_SAVES=<name>: the launcher's own save folder for co-op characters (Saves\\<name>), split-screen or not.
		// Else each player of a split-screen has Saves\\Coop_P<n>, apart from each other's and from ordinary games'.
		// (F4MP_TEST: automated tests keep theirs away from the players' real co-op saves.)
		const auto named = Env("F4MP_SAVES");
		const bool plain = !named.empty() && std::ranges::all_of(named, [](unsigned char c) { return std::isalnum(c) || c == '_'; });
		if (Player() == 0 && !plain) {
			return;
		}
		static std::string folder = plain ? std::format("Saves\\{}\\", named) : std::format("Saves\\Coop_{}P{}\\", GetEnvironmentVariableA("F4MP_TEST", nullptr, 0) ? "Test_" : "", Player());
		const auto         setting = RE::GetINISetting("sLocalSavePath:General");
		if (!setting) {
			REX::ERROR("LocalCoop: save folder setting not found; saves are NOT separated");
			return;
		}
		PWSTR docs = nullptr;
		if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Documents, 0, nullptr, &docs))) {
			std::error_code ec;
			std::filesystem::create_directories(std::filesystem::path{ docs } / "My Games" / "Fallout4" / folder, ec);
			CoTaskMemFree(docs);
		}
		setting->SetString(folder.data());
		REX::INFO("LocalCoop: saves go to {}", folder);
	}

	std::uint64_t Heartbeat()
	{
		return polls.load() + capsPolls.load();
	}

	std::string PadCommand(std::string_view a_args)
	{
		std::scoped_lock lock{ padLock };
		if (a_args.empty()) {
			const auto now = Clock::now();
			XINPUT_STATE real{};
			bool         xbox = false;
			for (DWORD i = 0; useXbox && realGetState && i < 4 && !xbox; ++i) {
				xbox = realGetState(i, &real) == ERROR_SUCCESS;
			}
			return std::format("player {} pad {} polls {} caps {} virtual {} xbox {} hid {} ({}) lx {} ly {} rx {} ry {} buttons {:04X}",
				Player(), allowPad ? "on" : "blocked", polls.load(), capsPolls.load(), now < virtualUntil, xbox,
				hidSeen != Clock::time_point{} && now - hidSeen < 5s, hidName.empty() ? "none" : hidName,
				hidPad.sThumbLX, hidPad.sThumbLY, hidPad.sThumbRX, hidPad.sThumbRY, hidPad.wButtons);
		}
		if (a_args == "off") {
			virtualUntil = {};
			++packet;
			return "ok";
		}

		std::istringstream in{ std::string{ a_args } };
		float              lx = 0, ly = 0, rx = 0, ry = 0, lt = 0, rt = 0;
		std::string        buttons = "0";
		int                ms = 500;
		if (!(in >> lx >> ly >> rx >> ry >> lt >> rt)) {
			return "usage: pad <lx> <ly> <rx> <ry> <lt> <rt> [buttons hex] [ms] | pad off | pad";
		}
		in >> buttons >> ms;

		const auto axis = [](float a_value) { return static_cast<SHORT>(std::clamp(a_value, -1.0f, 1.0f) * 32767.0f); };
		const auto trigger = [](float a_value) { return static_cast<BYTE>(std::clamp(a_value, 0.0f, 1.0f) * 255.0f); };
		virtualPad = {};
		virtualPad.sThumbLX = axis(lx);
		virtualPad.sThumbLY = axis(ly);
		virtualPad.sThumbRX = axis(rx);
		virtualPad.sThumbRY = axis(ry);
		virtualPad.bLeftTrigger = trigger(lt);
		virtualPad.bRightTrigger = trigger(rt);
		virtualPad.wButtons = static_cast<WORD>(std::strtoul(buttons.c_str(), nullptr, 16));
		virtualUntil = Clock::now() + std::chrono::milliseconds{ std::clamp(ms, 0, 60000) };
		++packet;
		return "ok";
	}
}

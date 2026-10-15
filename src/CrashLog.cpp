// Copyright (c) 2026 Skitzelles - part of COOP Fallout, a fork of F4Multiplayer (github.com/Jolley71717/F4Multiplayer).
// GPL-3.0-or-later with the Modding and Linking exceptions; see LICENSE and EXCEPTIONS.

#include "pch.h"

#include "CrashLog.h"

#include <ShlObj.h>
#include <Windows.h>

#undef ERROR

namespace CrashLog
{
	namespace
	{
		constexpr int MAX_REPORTS = 12;  // first-chance exceptions the game handles itself must not fill the disk
		constexpr int MAX_FRAMES = 40;

		wchar_t           path[MAX_PATH]{};
		std::atomic<int>  reports{ 0 };
		std::atomic<bool> exitSeen{ false };

		// No heap, no logger: this runs while the process is falling over.
		void Write(const char* a_text)
		{
			if (!path[0]) {
				return;
			}
			const HANDLE file = CreateFileW(path, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
			if (file == INVALID_HANDLE_VALUE) {
				return;
			}
			DWORD written = 0;
			WriteFile(file, a_text, static_cast<DWORD>(strlen(a_text)), &written, nullptr);
			FlushFileBuffers(file);
			CloseHandle(file);
		}

		void Stamp(char* a_buffer, size_t a_size)
		{
			SYSTEMTIME now{};
			GetLocalTime(&now);
			_snprintf_s(a_buffer, a_size, _TRUNCATE, "[%02u:%02u:%02u.%03u] [%lu] ", now.wHour, now.wMinute, now.wSecond, now.wMilliseconds, GetCurrentThreadId());
		}

		// "Fallout4.exe+1A2B3C" for an address.
		void Where(std::uintptr_t a_address, char* a_buffer, size_t a_size)
		{
			HMODULE module = nullptr;
			char    name[MAX_PATH]{};
			if (a_address && GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCSTR>(a_address), &module) && module &&
				GetModuleFileNameA(module, name, MAX_PATH)) {
				const char* file = strrchr(name, '\\');
				_snprintf_s(a_buffer, a_size, _TRUNCATE, "%s+%llX", file ? file + 1 : name, static_cast<unsigned long long>(a_address - reinterpret_cast<std::uintptr_t>(module)));
			} else {
				_snprintf_s(a_buffer, a_size, _TRUNCATE, "%llX", static_cast<unsigned long long>(a_address));
			}
		}

		void WriteStack(CONTEXT a_context)
		{
			char line[400]{};
			char where[300]{};
			for (int i = 0; i < MAX_FRAMES && a_context.Rip; ++i) {
				Where(a_context.Rip, where, sizeof(where));
				_snprintf_s(line, sizeof(line), _TRUNCATE, "    %2d %s\r\n", i, where);
				Write(line);
				DWORD64    base = 0;
				const auto entry = RtlLookupFunctionEntry(a_context.Rip, &base, nullptr);
				if (entry) {
					void*   handlerData = nullptr;
					DWORD64 frame = 0;
					RtlVirtualUnwind(UNW_FLAG_NHANDLER, base, a_context.Rip, entry, &a_context, &handlerData, &frame, nullptr);
				} else {
					// A leaf function: the return address is on top of the stack.
					if (IsBadReadPtr(reinterpret_cast<void*>(a_context.Rsp), sizeof(DWORD64))) {
						break;
					}
					a_context.Rip = *reinterpret_cast<DWORD64*>(a_context.Rsp);
					a_context.Rsp += sizeof(DWORD64);
				}
			}
		}

		void WriteCurrentStack(const char* a_title)
		{
			char stamp[64]{};
			char line[200]{};
			Stamp(stamp, sizeof(stamp));
			_snprintf_s(line, sizeof(line), _TRUNCATE, "%s%s\r\n", stamp, a_title);
			Write(line);
			CONTEXT context{};
			RtlCaptureContext(&context);
			WriteStack(context);
		}

		bool Fatal(DWORD a_code)
		{
			switch (a_code) {
			case EXCEPTION_ACCESS_VIOLATION:
			case EXCEPTION_STACK_OVERFLOW:
			case EXCEPTION_ILLEGAL_INSTRUCTION:
			case EXCEPTION_PRIV_INSTRUCTION:
			case EXCEPTION_INT_DIVIDE_BY_ZERO:
			case EXCEPTION_IN_PAGE_ERROR:
			case EXCEPTION_ARRAY_BOUNDS_EXCEEDED:
			case EXCEPTION_NONCONTINUABLE_EXCEPTION:
			case 0xC0000374:  // heap corruption
			case 0xC0000409:  // stack buffer overrun / fast fail
			case 0xC0000420:  // assertion
				return true;
			default:
				return false;
			}
		}

		void Report(const char* a_kind, EXCEPTION_POINTERS* a_info)
		{
			const auto record = a_info->ExceptionRecord;
			char       stamp[64]{};
			char       where[300]{};
			char       line[700]{};
			Stamp(stamp, sizeof(stamp));
			Where(reinterpret_cast<std::uintptr_t>(record->ExceptionAddress), where, sizeof(where));
			if (record->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && record->NumberParameters >= 2) {
				_snprintf_s(line, sizeof(line), _TRUNCATE, "%s%s exception %08lX at %s (%s address %llX)\r\n", stamp, a_kind, record->ExceptionCode, where,
					record->ExceptionInformation[0] == 0 ? "reading" : record->ExceptionInformation[0] == 1 ? "writing" : "executing",
					static_cast<unsigned long long>(record->ExceptionInformation[1]));
			} else {
				_snprintf_s(line, sizeof(line), _TRUNCATE, "%s%s exception %08lX at %s\r\n", stamp, a_kind, record->ExceptionCode, where);
			}
			Write(line);
			if (const auto c = a_info->ContextRecord) {
				_snprintf_s(line, sizeof(line), _TRUNCATE, "    rax=%llX rbx=%llX rcx=%llX rdx=%llX rsi=%llX rdi=%llX r8=%llX r9=%llX rsp=%llX rbp=%llX\r\n", c->Rax, c->Rbx, c->Rcx, c->Rdx, c->Rsi,
					c->Rdi, c->R8, c->R9, c->Rsp, c->Rbp);
				Write(line);
				// A stack overflow leaves almost no room: the first line above is what matters then.
				if (record->ExceptionCode != EXCEPTION_STACK_OVERFLOW) {
					WriteStack(*c);
				}
			}
		}

		LONG CALLBACK FirstChance(EXCEPTION_POINTERS* a_info)
		{
			if (a_info && a_info->ExceptionRecord && Fatal(a_info->ExceptionRecord->ExceptionCode) && reports.fetch_add(1) < MAX_REPORTS) {
				Report("first-chance", a_info);
			}
			return EXCEPTION_CONTINUE_SEARCH;
		}

		LPTOP_LEVEL_EXCEPTION_FILTER previousFilter = nullptr;

		LONG WINAPI Unhandled(EXCEPTION_POINTERS* a_info)
		{
			if (a_info && a_info->ExceptionRecord) {
				Report("UNHANDLED", a_info);
			}
			return previousFilter ? previousFilter(a_info) : EXCEPTION_CONTINUE_SEARCH;
		}

		// The game's own calls to leave. (Our own imports are untouched, so these reach the real ones.)
		void WINAPI LoggedExitProcess(UINT a_code)
		{
			if (!exitSeen.exchange(true)) {
				char title[80]{};
				_snprintf_s(title, sizeof(title), _TRUNCATE, "the game called ExitProcess(%u)", a_code);
				WriteCurrentStack(title);
			}
			ExitProcess(a_code);
		}

		BOOL WINAPI LoggedTerminateProcess(HANDLE a_process, UINT a_code)
		{
			if ((a_process == GetCurrentProcess() || GetProcessId(a_process) == GetCurrentProcessId()) && !exitSeen.exchange(true)) {
				char title[80]{};
				_snprintf_s(title, sizeof(title), _TRUNCATE, "the game called TerminateProcess on itself (%u)", a_code);
				WriteCurrentStack(title);
			}
			return TerminateProcess(a_process, a_code);
		}

		// ExitProcess reached by any other road (the C runtime's exit, another module).
		struct AtUnload
		{
			~AtUnload()
			{
				if (path[0] && !exitSeen.exchange(true)) {
					char stamp[64]{};
					char line[200]{};
					Stamp(stamp, sizeof(stamp));
					_snprintf_s(line, sizeof(line), _TRUNCATE, "%sthe process is exiting in an orderly way (plugin unloading)\r\n", stamp);
					Write(line);
				}
			}
		} atUnload;
	}

	void Install(const std::string& a_suffix)
	{
		PWSTR docs = nullptr;
		if (FAILED(SHGetKnownFolderPath(FOLDERID_Documents, 0, nullptr, &docs)) || !docs) {
			return;
		}
		const auto suffix = std::wstring(a_suffix.begin(), a_suffix.end());
		_snwprintf_s(path, MAX_PATH, _TRUNCATE, L"%s\\My Games\\Fallout4\\F4SE\\F4Multiplayer%s_crash.log", docs, suffix.c_str());
		CoTaskMemFree(docs);

		AddVectoredExceptionHandler(0, &FirstChance);
		previousFilter = SetUnhandledExceptionFilter(&Unhandled);
		REL::PatchIAT(&LoggedExitProcess, "KERNEL32.dll", "ExitProcess");
		REL::PatchIAT(&LoggedTerminateProcess, "KERNEL32.dll", "TerminateProcess");

		char stamp[64]{};
		char line[200]{};
		Stamp(stamp, sizeof(stamp));
		_snprintf_s(line, sizeof(line), _TRUNCATE, "%s---- game started, process %lu\r\n", stamp, GetCurrentProcessId());
		Write(line);
	}

	void Note(const char* a_text)
	{
		char stamp[64]{};
		char line[500]{};
		Stamp(stamp, sizeof(stamp));
		_snprintf_s(line, sizeof(line), _TRUNCATE, "%s%s\r\n", stamp, a_text);
		Write(line);
	}
}

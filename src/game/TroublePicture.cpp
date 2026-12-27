#include "game/TroublePicture.h"

#include <Windows.h>

#include <wincodec.h>

#include <cstdint>
#include <format>
#include <utility>
#include <vector>

#undef ERROR

namespace TroublePicture
{
	namespace
	{
		template <class T>
		struct Com
		{
			T* it = nullptr;
			Com() = default;
			Com(const Com&) = delete;
			Com& operator=(const Com&) = delete;
			~Com()
			{
				if (it) {
					it->Release();
				}
			}
			T* operator->() const { return it; }
			T** operator&() { return &it; }
		};

		// The biggest window of our process that shows.
		HWND OurWindow()
		{
			struct Found
			{
				HWND window = nullptr;
				long area = 0;
			} found;
			EnumWindows([](HWND a_window, LPARAM a_found) -> BOOL {
				DWORD pid = 0;
				GetWindowThreadProcessId(a_window, &pid);
				RECT r{};
				if (pid == GetCurrentProcessId() && IsWindowVisible(a_window) && !IsIconic(a_window) && GetClientRect(a_window, &r)) {
					auto& best = *reinterpret_cast<Found*>(a_found);
					if (const auto area = r.right * r.bottom; area > best.area) {
						best = { a_window, area };
					}
				}
				return TRUE;
			},
				reinterpret_cast<LPARAM>(&found));
			return found.window;
		}

		std::string Write(const std::filesystem::path& a_file, std::vector<std::uint8_t>& a_pixels, UINT a_width, UINT a_height)
		{
			Com<IWICImagingFactory> factory;
			auto                    hr = CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory));
			if (FAILED(hr)) {
				return std::format("no imaging ({:08X})", static_cast<std::uint32_t>(hr));
			}
			Com<IWICBitmap>            bitmap;
			Com<IWICBitmapScaler>      scaler;
			Com<IWICFormatConverter>   converter;
			Com<IWICStream>            stream;
			Com<IWICBitmapEncoder>     encoder;
			Com<IWICBitmapFrameEncode> frame;
			const auto width = (std::min)(a_width, static_cast<UINT>(MAX_WIDTH));
			const auto height = static_cast<UINT>(std::uint64_t{ a_height } * width / a_width);
			auto       format = GUID_WICPixelFormat24bppBGR;
			const auto step = [&hr](HRESULT a_result) {
				hr = a_result;
				return SUCCEEDED(a_result);
			};
			const bool done = step(factory->CreateBitmapFromMemory(a_width, a_height, GUID_WICPixelFormat32bppBGR, a_width * 4, static_cast<UINT>(a_pixels.size()), a_pixels.data(), &bitmap)) &&
			                  step(factory->CreateBitmapScaler(&scaler)) && step(scaler->Initialize(bitmap.it, width, height, WICBitmapInterpolationModeFant)) &&
			                  step(factory->CreateFormatConverter(&converter)) &&
			                  step(converter->Initialize(scaler.it, GUID_WICPixelFormat24bppBGR, WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom)) &&
			                  step(factory->CreateStream(&stream)) && step(stream->InitializeFromFilename(a_file.c_str(), GENERIC_WRITE)) &&
			                  step(factory->CreateEncoder(GUID_ContainerFormatJpeg, nullptr, &encoder)) && step(encoder->Initialize(stream.it, WICBitmapEncoderNoCache)) &&
			                  step(encoder->CreateNewFrame(&frame, nullptr)) && step(frame->Initialize(nullptr)) && step(frame->SetSize(width, height)) &&
			                  step(frame->SetPixelFormat(&format)) && step(frame->WriteSource(converter.it, nullptr)) && step(frame->Commit()) && step(encoder->Commit());
			return done ? std::string{} : std::format("not saved ({:08X})", static_cast<std::uint32_t>(hr));
		}
	}

	std::string Save(const std::filesystem::path& a_file)
	{
		const auto window = OurWindow();
		RECT       r{};
		if (!window || !GetClientRect(window, &r) || r.right <= 0 || r.bottom <= 0) {
			return "the game's window doesn't show";
		}
		const auto                width = r.right, height = r.bottom;
		std::vector<std::uint8_t> pixels(static_cast<std::size_t>(width) * height * 4);
		const auto                screen = GetDC(window);
		const auto                memory = CreateCompatibleDC(screen);
		const auto                bitmap = CreateCompatibleBitmap(screen, width, height);
		const auto                before = SelectObject(memory, bitmap);
		// The client area (1) with what the graphics card drew in it (2, PW_RENDERFULLCONTENT), also when another window covers it.
		const bool drawn = PrintWindow(window, memory, 1 | 2) != FALSE;
		SelectObject(memory, before);
		BITMAPINFO info{};
		info.bmiHeader = { sizeof(BITMAPINFOHEADER), width, -height, 1, 32, BI_RGB };
		const bool read = drawn && GetDIBits(memory, bitmap, 0, height, pixels.data(), &info, DIB_RGB_COLORS) == height;
		DeleteObject(bitmap);
		DeleteDC(memory);
		ReleaseDC(window, screen);
		if (!read) {
			return "the window gave no picture";
		}
		const auto com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
		auto       why = Write(a_file, pixels, static_cast<UINT>(width), static_cast<UINT>(height));
		if (SUCCEEDED(com)) {
			CoUninitialize();
		}
		return why;
	}
}

// Package the OpenCorrect PNG as multi-resolution Windows icon resources.
// icon_gen.exe <logo.png> <active.ico> <paused.ico> <preview.png>
#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>

#include <cstdio>
#include <fstream>
#include <vector>

using namespace Gdiplus;

namespace
{
    bool PngEncoder(CLSID *clsid)
    {
        UINT count = 0, bytes = 0;
        GetImageEncodersSize(&count, &bytes);
        std::vector<BYTE> buffer(bytes);
        auto *encoders = reinterpret_cast<ImageCodecInfo *>(buffer.data());
        GetImageEncoders(count, bytes, encoders);
        for (UINT i = 0; i < count; ++i)
        {
            if (wcscmp(encoders[i].MimeType, L"image/png") == 0)
            {
                *clsid = encoders[i].Clsid;
                return true;
            }
        }
        return false;
    }

    std::vector<BYTE> ToPng(Bitmap &bitmap, const CLSID &png)
    {
        std::vector<BYTE> result;
        IStream *stream = nullptr;
        if (FAILED(CreateStreamOnHGlobal(nullptr, TRUE, &stream)))
            return result;
        if (bitmap.Save(stream, &png, nullptr) == Ok)
        {
            STATSTG stat{};
            stream->Stat(&stat, STATFLAG_NONAME);
            result.resize(static_cast<size_t>(stat.cbSize.QuadPart));
            LARGE_INTEGER zero{};
            stream->Seek(zero, STREAM_SEEK_SET, nullptr);
            ULONG read = 0;
            stream->Read(result.data(), static_cast<ULONG>(result.size()), &read);
        }
        stream->Release();
        return result;
    }

    void Put16(std::vector<BYTE> &out, WORD value)
    {
        out.push_back(static_cast<BYTE>(value & 0xFF));
        out.push_back(static_cast<BYTE>(value >> 8));
    }

    void Put32(std::vector<BYTE> &out, DWORD value)
    {
        for (int i = 0; i < 4; ++i)
            out.push_back(static_cast<BYTE>((value >> (8 * i)) & 0xFF));
    }

    // An .ico with one PNG-compressed image per size (supported since
    // Windows Vista, at every size).
    bool WriteIco(const wchar_t *path, const CLSID &png, Bitmap &logo, bool enabled)
    {
        const int sizes[] = { 16, 20, 24, 28, 32, 40, 48, 64, 96, 128, 256 };
        const size_t count = sizeof(sizes) / sizeof(sizes[0]);
        std::vector<std::vector<BYTE>> images;
        // The supplied square artwork has transparent padding. Fit its
        // visible mark inside the Windows icon grid, including the check tip.
        if (logo.GetWidth() != 2048 || logo.GetHeight() != 2048) return false;
        ColorMatrix muted = {{
            {0.21f, 0.21f, 0.21f, 0, 0},
            {0.72f, 0.72f, 0.72f, 0, 0},
            {0.07f, 0.07f, 0.07f, 0, 0},
            {0, 0, 0, 0.82f, 0},
            {0.06f, 0.06f, 0.06f, 0, 1}
        }};
        ImageAttributes attrs;
        if (!enabled) attrs.SetColorMatrix(&muted);
        for (int size : sizes)
        {
            Bitmap bitmap(size, size, PixelFormat32bppARGB);
            {
                Graphics g(&bitmap);
                g.Clear(Color(0, 0, 0, 0));
                g.SetPixelOffsetMode(PixelOffsetModeHalf);
                g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
                if (g.DrawImage(&logo, Rect(0, 0, size, size), 210, 178, 1696, 1696, UnitPixel, &attrs) != Ok)
                    return false;
            }
            images.push_back(ToPng(bitmap, png));
            if (images.back().empty()) return false;
        }
        std::vector<BYTE> out;
        Put16(out, 0);
        Put16(out, 1); // icon
        Put16(out, static_cast<WORD>(count));
        DWORD offset = static_cast<DWORD>(6 + 16 * count);
        for (size_t i = 0; i < count; ++i)
        {
            out.push_back(static_cast<BYTE>(sizes[i] >= 256 ? 0 : sizes[i]));
            out.push_back(static_cast<BYTE>(sizes[i] >= 256 ? 0 : sizes[i]));
            out.push_back(0); // no palette
            out.push_back(0);
            Put16(out, 1);    // planes
            Put16(out, 32);   // bits per pixel
            Put32(out, static_cast<DWORD>(images[i].size()));
            Put32(out, offset);
            offset += static_cast<DWORD>(images[i].size());
        }
        for (const auto &image : images)
            out.insert(out.end(), image.begin(), image.end());

        std::ofstream file(path, std::ios::binary);
        file.write(reinterpret_cast<const char *>(out.data()), static_cast<std::streamsize>(out.size()));
        return file.good();
    }

    // Load the written frames through Windows, as Explorer and the tray do.
    bool WritePreview(const wchar_t *path, const CLSID &png, const wchar_t *active, const wchar_t *paused)
    {
        Bitmap sheet(520, 200, PixelFormat32bppRGB);
        Graphics g(&sheet);
        HDC dc = g.GetHDC();
        for (int row = 0; row < 2; ++row)
        {
            RECT band{0, row*100, 520, row*100+100};
            auto background = CreateSolidBrush(row ? RGB(244,244,244) : RGB(32,32,32));
            FillRect(dc, &band, background);
            DeleteObject(background);
            int x = 14;
            for (auto file : {active, paused})
            {
                for (int size : {16,20,24,32,48,64})
                {
                    auto icon = static_cast<HICON>(LoadImageW(nullptr, file, IMAGE_ICON, size, size, LR_LOADFROMFILE));
                    if (!icon) { g.ReleaseHDC(dc); return false; }
                    DrawIconEx(dc, x, row*100 + (100-size)/2, icon, size, size, 0, nullptr, DI_NORMAL);
                    DestroyIcon(icon);
                    x += size + 8;
                }
            }
        }
        g.ReleaseHDC(dc);
        return sheet.Save(path, &png, nullptr) == Ok;
    }
}

int wmain(int argc, wchar_t **argv)
{
    if (argc != 5)
    {
        wprintf(L"usage: icon_gen.exe <logo.png> <active.ico> <paused.ico> <preview.png>\n");
        return 2;
    }
    GdiplusStartupInput input;
    ULONG_PTR token = 0;
    if (GdiplusStartup(&token, &input, nullptr) != Ok) return 1;
    CLSID png{};
    bool ok = false;
    {
        Bitmap logo(argv[1]);
        ok = logo.GetLastStatus() == Ok && PngEncoder(&png) && WriteIco(argv[2], png, logo, true) &&
            WriteIco(argv[3], png, logo, false) && WritePreview(argv[4], png, argv[2], argv[3]);
    }
    GdiplusShutdown(token);
    wprintf(ok ? L"Packaged and loaded both icon variants\n" : L"Icon conversion failed\n");
    return ok ? 0 : 1;
}

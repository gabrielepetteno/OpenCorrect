// Draws the suggestion bar in a few states and saves them as one PNG, to
// look at the bar without typing: bar_shot.exe <out.png>
// The bar shows for a moment in the bottom right corner of the main
// monitor (it never takes the focus), is captured, and hidden again.
#include "../ui/candidate_window.h"

#include <windows.h>
#include <algorithm>
#include <objidl.h>
#include <gdiplus.h>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

namespace
{
    struct State
    {
        const wchar_t *left;
        const wchar_t *middle;
        const wchar_t *right;
        bool active;
        COLORREF fill;
        COLORREF text;
    };

    void Pump()
    {
        for (int i = 0; i < 10; ++i)
        {
            MSG msg;
            while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE))
            {
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
            Sleep(30);
        }
    }

    // This thread's bar only: apps with the text service have their own
    // windows of the same class.
    HWND FindBar()
    {
        HWND found = nullptr;
        EnumThreadWindows(GetCurrentThreadId(), [](HWND hwnd, LPARAM param) -> BOOL {
            wchar_t name[64] = {};
            GetClassNameW(hwnd, name, 64);
            if (wcscmp(name, L"PredictiveInputCandidateWindow") != 0 || !IsWindowVisible(hwnd))
                return TRUE;
            *reinterpret_cast<HWND *>(param) = hwnd;
            return FALSE;
        }, reinterpret_cast<LPARAM>(&found));
        return found;
    }

    std::unique_ptr<Gdiplus::Bitmap> Capture(HWND hwnd)
    {
        RECT rect{};
        GetWindowRect(hwnd, &rect);
        int width = rect.right - rect.left;
        int height = rect.bottom - rect.top;
        HDC screen = GetDC(nullptr);
        HDC memory = CreateCompatibleDC(screen);
        HBITMAP bitmap = CreateCompatibleBitmap(screen, width, height);
        HGDIOBJ old = SelectObject(memory, bitmap);
        // Draw only the test control, never capture the desktop behind it.
        SetDCBrushColor(memory, RGB(32,32,32));
        RECT bounds{0,0,width,height};
        FillRect(memory,&bounds,static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
        HRGN clip = CreateRectRgn(0,0,width,height);
        if (GetWindowRgn(hwnd,clip) != ERROR) SelectClipRgn(memory,clip);
        DeleteObject(clip);
        SendMessageW(hwnd, WM_PRINTCLIENT, reinterpret_cast<WPARAM>(memory), PRF_CLIENT);
        SelectObject(memory, old);
        auto result = std::unique_ptr<Gdiplus::Bitmap>(Gdiplus::Bitmap::FromHBITMAP(bitmap, nullptr));
        DeleteObject(bitmap);
        DeleteDC(memory);
        ReleaseDC(nullptr, screen);
        return result;
    }

    bool PngEncoder(CLSID *clsid)
    {
        UINT count = 0, size = 0;
        Gdiplus::GetImageEncodersSize(&count, &size);
        std::vector<BYTE> buffer(size);
        auto *codecs = reinterpret_cast<Gdiplus::ImageCodecInfo *>(buffer.data());
        Gdiplus::GetImageEncoders(count, size, codecs);
        for (UINT i = 0; i < count; ++i)
        {
            if (wcscmp(codecs[i].MimeType, L"image/png") == 0)
            {
                *clsid = codecs[i].Clsid;
                return true;
            }
        }
        return false;
    }
}

int wmain(int argc, wchar_t **argv)
{
    if (argc < 2)
    {
        fwprintf(stderr, L"usage: bar_shot <out.png> [--light]\n");
        return 2;
    }
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    Gdiplus::GdiplusStartupInput input;
    ULONG_PTR token = 0;
    Gdiplus::GdiplusStartup(&token, &input, nullptr);

    const COLORREF white = RGB(255, 255, 255), dark = RGB(28, 28, 30);
    const COLORREF blue = RGB(0, 103, 192);
    const State states[] = {
        { L"\"Not\"", L"Notte", L"Notizie", false, white, dark },
        { L"\"giorn\"", L"giornata", L"giorno", true, white, dark },
        { L"serata", L"giornata", L"fortuna", false, white, dark },
        { L"\"anch\"", L"anche", L"ancora", true, blue, white },
    };

    RECT work{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    RECT caret{ work.right - 200, work.bottom - 20, work.right - 199, work.bottom - 2 };

    std::vector<std::unique_ptr<Gdiplus::Bitmap>> shots;
    {
        CandidateWindow bar; bar.SetStyle(argc > 2 && wcscmp(argv[2], L"--light") == 0 ? 12 : 13);
        for (const State &state : states)
        {
            bar.SetCandidates(state.left, state.middle, state.right, state.active);
            bar.SetActiveColors(state.fill, state.text);
            bar.ShowAt(caret);
            Pump();
            HWND hwnd = FindBar();
            if (hwnd != nullptr)
                shots.push_back(Capture(hwnd));
        }
        bar.Hide();
        Pump();
    }

    int width = 0, height = 0;
    const int gap = 16;
    for (auto &shot : shots)
    {
        width = (std::max)(width, static_cast<int>(shot->GetWidth()));
        height += static_cast<int>(shot->GetHeight()) + gap;
    }
    bool saved = false;
    if (!shots.empty())
    {
        Gdiplus::Bitmap sheet(width+40, height+16, PixelFormat32bppARGB);
        Gdiplus::Graphics graphics(&sheet);
        graphics.Clear(Gdiplus::Color(255, 32, 32, 32));
        int y = 16;
        for (auto &shot : shots)
        {
            graphics.DrawImage(shot.get(), (width+40-static_cast<int>(shot->GetWidth()))/2, y, shot->GetWidth(), shot->GetHeight());
            y += static_cast<int>(shot->GetHeight()) + gap;
        }
        CLSID png{};
        saved = PngEncoder(&png) && sheet.Save(argv[1], &png, nullptr) == Gdiplus::Ok;
    }
    shots.clear();
    Gdiplus::GdiplusShutdown(token);
    wprintf(saved ? L"saved %s\n" : L"couldn't save %s\n", argv[1]);
    return saved ? 0 : 1;
}

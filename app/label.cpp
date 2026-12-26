#include "label.h"

#include <windows.h>

namespace molecam {
namespace {

std::wstring shown;
bool shown_strong = false;
HFONT font = nullptr;
UINT font_dpi = 0;

LRESULT CALLBACK Handle(HWND window, UINT message, WPARAM w, LPARAM l) {
    if (message != WM_PAINT) return DefWindowProcW(window, message, w, l);
    PAINTSTRUCT paint;
    HDC dc = BeginPaint(window, &paint);
    RECT all;
    GetClientRect(window, &all);
    HBRUSH back = CreateSolidBrush(shown_strong ? RGB(255, 122, 89) : RGB(28, 36, 66));
    FillRect(dc, &all, back);
    DeleteObject(back);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, shown_strong ? RGB(20, 20, 30) : RGB(240, 244, 255));
    const HGDIOBJ old = SelectObject(dc, font);
    DrawTextW(dc, shown.c_str(), -1, &all, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    SelectObject(dc, old);
    EndPaint(window, &paint);
    return 0;
}

HWND Window() {
    static const HWND window = [] {
        WNDCLASSW type{};
        type.lpfnWndProc = Handle;
        type.hInstance = GetModuleHandleW(nullptr);
        type.lpszClassName = L"MoleCamLabel";
        RegisterClassW(&type);
        // Clicks go straight through it, and it never takes the keyboard.
        HWND h = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TRANSPARENT | WS_EX_LAYERED, type.lpszClassName, L"",
                                 WS_POPUP, 0, 0, 10, 10, nullptr, nullptr, type.hInstance, nullptr);
        if (h) {
            SetLayeredWindowAttributes(h, 0, 235, LWA_ALPHA);
            SetWindowDisplayAffinity(h, WDA_EXCLUDEFROMCAPTURE);
        }
        return h;
    }();
    return window;
}

}  // namespace

void SetLabel(const std::wstring& text, bool strong) {
    if (text == shown && strong == shown_strong) return;
    shown = text;
    shown_strong = strong;
    const HWND window = Window();
    if (!window) return;
    if (text.empty()) { ShowWindow(window, SW_HIDE); return; }
    const UINT dpi = GetDpiForSystem();
    if (dpi != font_dpi) {
        if (font) DeleteObject(font);
        font = CreateFontW(-MulDiv(12, int(dpi), 72), 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
        font_dpi = dpi;
    }
    HDC dc = GetDC(window);
    const HGDIOBJ old = SelectObject(dc, font);
    SIZE size{};
    GetTextExtentPoint32W(dc, text.c_str(), int(text.size()), &size);
    SelectObject(dc, old);
    ReleaseDC(window, dc);
    const int w = size.cx + size.cy * 2, h = size.cy * 9 / 5;
    SetWindowRgn(window, CreateRoundRectRgn(0, 0, w + 1, h + 1, h, h), FALSE);
    SetWindowPos(window, HWND_TOPMOST, (GetSystemMetrics(SM_CXSCREEN) - w) / 2, h / 3, w, h, SWP_NOACTIVATE | SWP_SHOWWINDOW);
    InvalidateRect(window, nullptr, TRUE);
}

}  // namespace molecam

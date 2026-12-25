//
//  FeatureTheme.h
//  VOpenKey AI, Windows
//
//  The colours, fonts and sizes of the windows of the VOpenKey AI features (suggestion bar, snippets, case bar, AI). One
//  place, so that they look alike and follow "light" or "dark" of Windows. Where the system has a colour for a thing
//  (the chosen item, its text) that colour is used, so contrast and high contrast themes are right without more work.
//
#pragma once
#include "stdafx.h"

namespace FeatureTheme {

struct Colors {
    COLORREF background;
    COLORREF border;
    COLORREF text;
    COLORREF secondaryText;   //hints, previews
    COLORREF chosen;          //background of the chosen item
    COLORREF chosenText;
    COLORREF field;           //background of a text box
    COLORREF accentText;      //badges, highlights, variable tokens
    COLORREF errorText;       //errors, failures
    COLORREF successText;     //connected, signed in, enabled
    COLORREF warningText;     //signed out, caution
};

inline bool usesLightTheme() {
    DWORD value = 1, size = sizeof(value);
    if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                     L"AppsUseLightTheme", RRF_RT_REG_DWORD, NULL, &value, &size) != ERROR_SUCCESS)
        return true;
    return value != 0;
}

inline Colors colors() {
    Colors c;
    bool light = usesLightTheme();
    c.background = light ? RGB(249, 249, 249) : RGB(44, 44, 44);
    c.border = light ? RGB(204, 204, 204) : RGB(78, 78, 78);
    c.text = light ? RGB(27, 27, 27) : RGB(255, 255, 255);
    c.secondaryText = light ? RGB(96, 96, 96) : RGB(176, 176, 176);
    c.chosen = GetSysColor(COLOR_HIGHLIGHT);
    c.chosenText = GetSysColor(COLOR_HIGHLIGHTTEXT);
    c.field = light ? RGB(255, 255, 255) : RGB(32, 32, 32);
    c.accentText = light ? RGB(0, 95, 195) : RGB(100, 175, 255);
    c.errorText = light ? RGB(200, 35, 35) : RGB(255, 115, 115);
    c.successText = light ? RGB(18, 125, 58) : RGB(87, 204, 130);
    c.warningText = light ? RGB(175, 95, 0) : RGB(245, 180, 65);
    return c;
}

/// Applies the Windows 10/11 dark or light title bar attribute dynamically via dwmapi.dll.
inline void applyWindowTheme(HWND hwnd) {
    if (!hwnd)
        return;
    HMODULE dwm = GetModuleHandleW(L"dwmapi.dll");
    if (!dwm)
        dwm = LoadLibraryW(L"dwmapi.dll");
    if (!dwm)
        return;
    typedef HRESULT (WINAPI *DwmSetWindowAttributeFn)(HWND, DWORD, LPCVOID, DWORD);
    DwmSetWindowAttributeFn setAttr = (DwmSetWindowAttributeFn)GetProcAddress(dwm, "DwmSetWindowAttribute");
    if (!setAttr)
        return;
    BOOL dark = usesLightTheme() ? FALSE : TRUE;
    const DWORD kDwmwaUseImmersiveDarkMode = 20;
    const DWORD kDwmwaUseImmersiveDarkModeBefore20H1 = 19;
    if (FAILED(setAttr(hwnd, kDwmwaUseImmersiveDarkMode, &dark, sizeof(dark))))
        setAttr(hwnd, kDwmwaUseImmersiveDarkModeBefore20H1, &dark, sizeof(dark));
}

inline bool isThemeChangeMessage(UINT message, LPARAM lParam) {
    if (message == WM_THEMECHANGED)
        return true;
    if (message == WM_SETTINGCHANGE && lParam != 0)
        return wcscmp((const wchar_t*)lParam, L"ImmersiveColorSet") == 0;
    return false;
}

/// The dpi of the main screen. The program declares itself DPI aware (DeclareDPIAware.manifest).
inline int dpi() {
    HDC screen = GetDC(NULL);
    int value = GetDeviceCaps(screen, LOGPIXELSX);
    ReleaseDC(NULL, screen);
    return value > 0 ? value : 96;
}

inline int scale(int pixelsAt96, int currentDpi) {
    return MulDiv(pixelsAt96, currentDpi, 96);
}

/// Segoe UI of a size in points. The caller deletes it.
inline HFONT font(int points, int currentDpi, bool bold = false) {
    return CreateFontW(-MulDiv(points, currentDpi, 72), 0, 0, 0, bold ? FW_SEMIBOLD : FW_NORMAL, FALSE, FALSE, FALSE,
                       DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                       DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
}

} // namespace FeatureTheme

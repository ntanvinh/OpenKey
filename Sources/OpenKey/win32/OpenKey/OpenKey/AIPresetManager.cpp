//
//  AIPresetManager.cpp
//  VOpenKey AI, Windows
//
#include "stdafx.h"
#include "AIPresetManager.h"
#include "FeatureStorage.h"
#include "FeatureTheme.h"
#include "FeatureWindows.h"
#include "SnippetService.h"
#include <algorithm>
#include <memory>

namespace {

const wchar_t kClassName[] = L"VOpenKeyAIPresetManager";

enum {
    kIdList = 201,
    kIdTitle,
    kIdSummary,
    kIdInstruction,
    kIdAdd,
    kIdDelete,
    kIdUp,
    kIdDown,
    kIdPin,
    kIdDone,
    kIdIntro,
    kIdHint
};

const UINT_PTR kTimerSave = 1;
const UINT kSaveDelayMs = 400;        //changes made in quick succession (typing) are saved once

std::unique_ptr<vpreset::UserPresets> g_presets;
const vpreset::Presets* g_system = NULL;
void (*g_closed)() = NULL;

HWND g_window = NULL, g_owner = NULL;
HWND g_intro, g_list, g_title, g_summary, g_instruction, g_add, g_delete, g_up, g_down, g_pin, g_done, g_hint;
HWND g_labelTitle, g_labelSummary, g_labelInstruction;
HFONT g_font = NULL;
HBRUSH g_fieldBrush = NULL, g_backgroundBrush = NULL;
int g_dpi = 96;
bool g_filling = false;               //the fields are being filled from the list: that is not an edit by the user
std::vector<std::string> g_shown;     //the id of each row of the list

std::wstring presetFile() {
    std::wstring folder = FeatureStorage::dataFolder();
    return folder.empty() ? folder : folder + L"\\ai-presets-user.json";
}

int px(int at96) {
    return FeatureTheme::scale(at96, g_dpi);
}

//A multi line edit box gives its line breaks as CR LF; the file keeps LF
std::string fromEdit(HWND control) {
    int length = GetWindowTextLengthW(control);
    std::wstring wide((size_t)length + 1, L'\0');
    GetWindowTextW(control, &wide[0], length + 1);
    wide.resize((size_t)length);
    wide.erase(std::remove(wide.begin(), wide.end(), L'\r'), wide.end());
    return wideStringToUtf8(wide);
}

std::wstring toEdit(const std::string& utf8) {
    std::wstring text = utf8ToWideString(utf8);
    std::wstring result;
    for (size_t i = 0; i < text.size(); i++) {
        if (text[i] == L'\n' && (i == 0 || text[i - 1] != L'\r'))
            result += L'\r';
        result += text[i];
    }
    return result;
}

std::string selectedId() {
    int row = (int)SendMessageW(g_list, LB_GETCURSEL, 0, 0);
    return row >= 0 && (size_t)row < g_shown.size() ? g_shown[(size_t)row] : std::string();
}

std::wstring rowText(const std::string& id) {
    const vpreset::UserPreset* own = g_presets->find(id);
    const vpreset::Preset* ready = vpreset::find(*g_system, id);
    std::wstring title = utf8ToWideString(own != NULL ? own->title : (ready != NULL ? ready->title : std::string()));
    if (title.empty())
        title = L"(chưa đặt tên)";
    return g_presets->isPinned(id) ? L"\x2605 " + title : title;
}

void updateControls() {
    std::string id = selectedId();
    const vpreset::UserPreset* own = g_presets->find(id);
    bool pinned = g_presets->isPinned(id), canPin = pinned || g_presets->canPinMore();
    int row = (int)SendMessageW(g_list, LB_GETCURSEL, 0, 0);
    EnableWindow(g_add, g_presets->canAddMore());
    EnableWindow(g_delete, own != NULL);
    EnableWindow(g_up, pinned && row > 0);
    EnableWindow(g_down, pinned && row + 1 < (int)g_presets->pinnedIds().size());         //the pinned ones come first
    EnableWindow(g_pin, !id.empty() && canPin);
    SetWindowTextW(g_pin, pinned ? L"Bỏ ghim" : (canPin ? L"Ghim vào Yêu thích" : L"Đã ghim đủ 10 kiểu"));
    SetWindowTextW(g_hint, id.empty() ? L"Chưa có kiểu nào. Bấm \"Thêm\" để tạo kiểu của riêng bạn."
                         : own == NULL ? L"Kiểu có sẵn: ghim, bỏ ghim và sắp xếp được, không sửa được nội dung."
                         : own->usable() ? L"Đoạn văn trong ô yêu cầu được tự gắn vào sau câu lệnh này."
                                         : L"Cần có tiêu đề và câu lệnh thì nút mới hiện ra. Ví dụ câu lệnh: \"Dịch sang tiếng Nhật, giọng lịch sự.\"");
}

void showSelected() {
    std::string id = selectedId();
    const vpreset::UserPreset* own = g_presets->find(id);
    const vpreset::Preset* ready = own == NULL ? vpreset::find(*g_system, id) : NULL;
    g_filling = true;
    SetWindowTextW(g_title, utf8ToWideString(own != NULL ? own->title : (ready != NULL ? ready->title : std::string())).c_str());
    SetWindowTextW(g_summary, utf8ToWideString(own != NULL ? own->summary : (ready != NULL ? ready->summary : std::string())).c_str());
    SetWindowTextW(g_instruction, toEdit(own != NULL ? own->instruction : (ready != NULL ? ready->instruction : std::string())).c_str());
    g_filling = false;
    //a ready-made one can be read, not changed
    HWND fields[] = {g_title, g_summary, g_instruction};
    for (int i = 0; i < 3; i++) {
        EnableWindow(fields[i], !id.empty());
        SendMessageW(fields[i], EM_SETREADONLY, own == NULL, 0);
    }
    updateControls();
}

//The list again, with the row of `id` selected; when it is not there any more, the row that took its place
void fillList(const std::string& id) {
    int row = (std::max)(0, (int)SendMessageW(g_list, LB_GETCURSEL, 0, 0));
    g_shown = g_presets->favorites();
    SendMessageW(g_list, LB_RESETCONTENT, 0, 0);
    for (size_t i = 0; i < g_shown.size(); i++) {
        SendMessageW(g_list, LB_ADDSTRING, 0, (LPARAM)rowText(g_shown[i]).c_str());
        if (g_shown[i] == id)
            row = (int)i;
    }
    row = (std::min)(row, (int)g_shown.size() - 1);
    SendMessageW(g_list, LB_SETCURSEL, (WPARAM)row, 0);
    showSelected();
}

void editedByUser() {
    std::string id = selectedId();
    if (g_filling || g_presets->find(id) == NULL)
        return;
    vpreset::UserPreset changed;
    changed.id = id;
    changed.title = fromEdit(g_title);
    changed.summary = fromEdit(g_summary);
    changed.instruction = fromEdit(g_instruction);
    g_presets->update(changed);
    SetTimer(g_window, kTimerSave, kSaveDelayMs, NULL);
    //the title in the list follows what is typed
    int row = (int)SendMessageW(g_list, LB_GETCURSEL, 0, 0);
    SendMessageW(g_list, LB_DELETESTRING, row, 0);
    SendMessageW(g_list, LB_INSERTSTRING, row, (LPARAM)rowText(id).c_str());
    SendMessageW(g_list, LB_SETCURSEL, row, 0);
    updateControls();
}

void addPreset() {
    vpreset::UserPreset preset;
    preset.id = SnippetService::newIdentifier();
    preset.title = wideStringToUtf8(L"Kiểu mới");
    if (!g_presets->add(preset))
        return;
    AIPresetManager::save();
    fillList(preset.id);
    SetFocus(g_title);
    SendMessageW(g_title, EM_SETSEL, 0, -1);
}

void deletePreset() {
    std::string id = selectedId();
    const vpreset::UserPreset* own = g_presets->find(id);
    if (own == NULL)
        return;
    std::wstring question = L"Xoá kiểu \"" + utf8ToWideString(own->title) + L"\"?\n\nKhông thể hoàn tác việc này.";
    //the destructive button is never the default
    if (MessageBoxW(g_window, question.c_str(), L"Xoá kiểu chuyển đổi", MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES)
        return;
    g_presets->remove(id);
    AIPresetManager::save();
    fillList("");
    SetFocus(g_list);                 //the button that was pressed may be off now
}

void movePreset(int delta) {
    std::string id = selectedId();
    if (!g_presets->movePinned(id, delta))
        return;
    AIPresetManager::save();
    fillList(id);
    if (!IsWindowEnabled(delta < 0 ? g_up : g_down))
        SetFocus(g_list);
}

void togglePin() {
    std::string id = selectedId();
    if (!(g_presets->isPinned(id) ? g_presets->unpin(id) : g_presets->pin(id)))
        return;
    AIPresetManager::save();
    fillList(id);
    if (!IsWindowEnabled(g_pin))
        SetFocus(g_list);
}

void layout() {
    RECT client;
    GetClientRect(g_window, &client);
    int width = client.right, height = client.bottom;
    int pad = px(12), gap = px(6), listWidth = (std::max)(px(220), width / 3);
    int buttonHeight = px(30), buttonsTop = height - pad - buttonHeight;

    MoveWindow(g_intro, pad, pad, width - pad * 2, px(40), TRUE);
    int top = pad + px(48);
    MoveWindow(g_list, pad, top, listWidth, buttonsTop - buttonHeight - gap - pad - top, TRUE);
    int buttonWidth = (listWidth - gap) / 2;
    MoveWindow(g_up, pad, buttonsTop - buttonHeight - gap, buttonWidth, buttonHeight, TRUE);
    MoveWindow(g_down, pad + buttonWidth + gap, buttonsTop - buttonHeight - gap, buttonWidth, buttonHeight, TRUE);
    MoveWindow(g_add, pad, buttonsTop, buttonWidth, buttonHeight, TRUE);
    MoveWindow(g_delete, pad + buttonWidth + gap, buttonsTop, buttonWidth, buttonHeight, TRUE);

    int left = pad * 2 + listWidth, right = width - pad;
    int labelHeight = px(20), fieldHeight = px(28);
    int y = top;
    MoveWindow(g_labelTitle, left, y, right - left, labelHeight, TRUE); y += labelHeight;
    MoveWindow(g_title, left, y, right - left, fieldHeight, TRUE); y += fieldHeight + px(8);
    MoveWindow(g_labelSummary, left, y, right - left, labelHeight, TRUE); y += labelHeight;
    MoveWindow(g_summary, left, y, right - left, fieldHeight, TRUE); y += fieldHeight + px(8);
    MoveWindow(g_labelInstruction, left, y, right - left, labelHeight, TRUE); y += labelHeight;
    int instructionBottom = buttonsTop - px(54);
    MoveWindow(g_instruction, left, y, right - left, (std::max)(px(60), instructionBottom - y), TRUE);
    MoveWindow(g_hint, left, instructionBottom + gap, right - left, px(40), TRUE);
    MoveWindow(g_pin, left, buttonsTop, px(170), buttonHeight, TRUE);
    MoveWindow(g_done, right - px(100), buttonsTop, px(100), buttonHeight, TRUE);
}

HWND child(const wchar_t* cls, const wchar_t* text, DWORD style, int id, DWORD exStyle = 0) {
    HWND control = CreateWindowExW(exStyle, cls, text, WS_CHILD | WS_VISIBLE | style, 0, 0, 10, 10, g_window,
                                   (HMENU)(INT_PTR)id, GetModuleHandleW(NULL), NULL);
    SendMessageW(control, WM_SETFONT, (WPARAM)g_font, TRUE);
    return control;
}

void makeBrushes() {
    FeatureTheme::Colors theme = FeatureTheme::colors();
    if (g_fieldBrush) DeleteObject(g_fieldBrush);
    if (g_backgroundBrush) DeleteObject(g_backgroundBrush);
    g_fieldBrush = CreateSolidBrush(theme.field);
    g_backgroundBrush = CreateSolidBrush(theme.background);
}

LRESULT CALLBACK windowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_SIZE:
        if (g_list)
            layout();
        return 0;
    case WM_GETMINMAXINFO: {
        MINMAXINFO* info = (MINMAXINFO*)lParam;
        info->ptMinTrackSize.x = px(580);
        info->ptMinTrackSize.y = px(420);
        return 0;
    }
    case WM_ERASEBKGND: {
        RECT client;
        GetClientRect(window, &client);
        FillRect((HDC)wParam, &client, g_backgroundBrush);
        return 1;
    }
    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORLISTBOX: {
        FeatureTheme::Colors theme = FeatureTheme::colors();
        SetTextColor((HDC)wParam, theme.text);
        SetBkColor((HDC)wParam, theme.field);
        return (LRESULT)g_fieldBrush;
    }
    case WM_CTLCOLORSTATIC: {        //also the fields of a ready-made conversion, which are read only
        FeatureTheme::Colors theme = FeatureTheme::colors();
        int id = GetDlgCtrlID((HWND)lParam);
        SetTextColor((HDC)wParam, id == kIdHint || id == kIdIntro ? theme.secondaryText : theme.text);
        SetBkColor((HDC)wParam, theme.background);
        return (LRESULT)g_backgroundBrush;
    }
    case WM_COMMAND:
        switch (LOWORD(wParam)) {
        case kIdList:
            if (HIWORD(wParam) == LBN_SELCHANGE)
                showSelected();
            break;
        case kIdTitle:
        case kIdSummary:
        case kIdInstruction:
            if (HIWORD(wParam) == EN_CHANGE)
                editedByUser();
            break;
        case kIdAdd: addPreset(); break;
        case kIdDelete: deletePreset(); break;
        case kIdUp: movePreset(-1); break;
        case kIdDown: movePreset(1); break;
        case kIdPin: togglePin(); break;
        case kIdDone:
        case IDCANCEL: //Esc
            AIPresetManager::close();
            break;
        }
        return 0;
    case WM_TIMER:
        if (wParam == kTimerSave) {
            KillTimer(window, kTimerSave);
            AIPresetManager::save();
        }
        return 0;
    case WM_SETTINGCHANGE:
    case WM_THEMECHANGED:
        if (FeatureTheme::isThemeChangeMessage(message, lParam)) {
            makeBrushes();
            FeatureTheme::applyWindowTheme(window);
            RedrawWindow(window, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_FRAME);
        }
        return 0;
    case WM_CLOSE:
        AIPresetManager::close();
        return 0;
    case WM_DESTROY:
        FeatureWindows::unregisterDialog(window);
        g_window = NULL;
        g_list = NULL;
        return 0;
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

bool create(HWND owner) {
    if (g_window)
        return true;
    HINSTANCE instance = GetModuleHandleW(NULL);
    WNDCLASSEXW wc = {sizeof(wc)};
    wc.lpfnWndProc = windowProc;
    wc.hInstance = instance;
    wc.lpszClassName = kClassName;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hIcon = LoadIcon(instance, MAKEINTRESOURCE(IDI_APP_ICON));
    if (!RegisterClassExW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
        return false;
    g_dpi = FeatureTheme::dpi();
    if (g_font) DeleteObject(g_font);
    g_font = FeatureTheme::font(10, g_dpi);
    makeBrushes();

    //above the AI window, which is itself above the others
    g_window = CreateWindowExW(WS_EX_TOPMOST, kClassName, L"Kiểu chuyển đổi của bạn - VOpenKey AI", WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_THICKFRAME | WS_CLIPCHILDREN,
                               0, 0, px(640), px(480), owner, NULL, instance, NULL);
    if (!g_window)
        return false;
    FeatureTheme::applyWindowTheme(g_window);
    FeatureWindows::registerDialog(g_window);
    g_intro = child(L"STATIC", L"Thẻ \"Yêu thích\" hiện các kiểu dưới đây, đúng thứ tự này (\x2605 là đã ghim). Muốn ghim một kiểu có sẵn, bấm chuột phải vào nút của nó trong cửa sổ Trợ lý AI.",
                    SS_NOPREFIX, kIdIntro);
    HWND list = child(L"LISTBOX", L"", WS_VSCROLL | WS_TABSTOP | LBS_NOTIFY | LBS_NOINTEGRALHEIGHT, kIdList, WS_EX_CLIENTEDGE);
    g_up = child(L"BUTTON", L"Lên trước", WS_TABSTOP | BS_PUSHBUTTON, kIdUp);
    g_down = child(L"BUTTON", L"Xuống sau", WS_TABSTOP | BS_PUSHBUTTON, kIdDown);
    g_add = child(L"BUTTON", L"Thêm", WS_TABSTOP | BS_PUSHBUTTON, kIdAdd);
    g_delete = child(L"BUTTON", L"Xoá", WS_TABSTOP | BS_PUSHBUTTON, kIdDelete);
    g_labelTitle = child(L"STATIC", L"Tiêu đề", 0, 0);
    g_title = child(L"EDIT", L"", WS_TABSTOP | ES_AUTOHSCROLL, kIdTitle, WS_EX_CLIENTEDGE);
    g_labelSummary = child(L"STATIC", L"Mô tả ngắn (hiện khi rê chuột vào nút, không bắt buộc)", 0, 0);
    g_summary = child(L"EDIT", L"", WS_TABSTOP | ES_AUTOHSCROLL, kIdSummary, WS_EX_CLIENTEDGE);
    g_labelInstruction = child(L"STATIC", L"Câu lệnh cho AI", 0, 0);
    g_instruction = child(L"EDIT", L"", WS_TABSTOP | WS_VSCROLL | ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN, kIdInstruction, WS_EX_CLIENTEDGE);
    g_hint = child(L"STATIC", L"", SS_NOPREFIX, kIdHint);
    g_pin = child(L"BUTTON", L"Ghim vào Yêu thích", WS_TABSTOP | BS_PUSHBUTTON, kIdPin);
    g_done = child(L"BUTTON", L"Xong", WS_TABSTOP | BS_PUSHBUTTON, kIdDone);
    g_list = list;                    //WM_SIZE lays the window out from here on
    layout();
    return true;
}

} // namespace

namespace AIPresetManager {

vpreset::UserPresets& presets(const vpreset::Presets& system) {
    if (!g_presets) {
        g_presets.reset(new vpreset::UserPresets());
        std::vector<std::string> ids;
        for (size_t i = 0; i < system.list.size(); i++)
            ids.push_back(system.list[i].id);
        std::wstring file = presetFile();
        bool exists = !file.empty() && GetFileAttributesW(file.c_str()) != INVALID_FILE_ATTRIBUTES;
        if (!g_presets->load(exists ? FeatureStorage::readFile(file) : std::string(), ids) && exists) {
            //not something this program wrote and not readable: keep it where the user can find it, then start over
            std::wstring kept = FeatureStorage::dataFolder() + L"\\ai-presets-user-unreadable-" + std::to_wstring(GetTickCount()) + L".json";
            MoveFileExW(file.c_str(), kept.c_str(), MOVEFILE_REPLACE_EXISTING);
        }
    }
    return *g_presets;
}

bool save() {
    std::wstring file = presetFile();
    return g_presets && !file.empty() && FeatureStorage::writeFile(file, g_presets->serialize());
}

void show(HWND owner, const vpreset::Presets& system, void (*closed)()) {
    presets(system);
    g_system = &system;
    if (!create(owner))
        return;
    g_owner = owner;
    g_closed = closed;
    fillList("");
    RECT over, rect;
    GetWindowRect(owner, &over);
    GetWindowRect(g_window, &rect);
    int width = rect.right - rect.left, height = rect.bottom - rect.top;
    SetWindowPos(g_window, HWND_TOPMOST, over.left + (over.right - over.left - width) / 2, over.top + (over.bottom - over.top - height) / 2, 0, 0,
                 SWP_NOSIZE | SWP_SHOWWINDOW);
    EnableWindow(owner, FALSE);
    SetForegroundWindow(g_window);
    SetFocus(g_shown.empty() ? g_add : g_list);
}

void close() {
    if (!g_window || !IsWindowVisible(g_window))
        return;
    KillTimer(g_window, kTimerSave);
    save();
    EnableWindow(g_owner, TRUE);      //before this window goes, or Windows gives the keyboard to another program
    ShowWindow(g_window, SW_HIDE);
    SetForegroundWindow(g_owner);
    if (g_closed)
        g_closed();
}

} // namespace AIPresetManager

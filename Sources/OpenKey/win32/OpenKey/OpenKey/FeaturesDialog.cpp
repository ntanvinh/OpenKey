//
//  FeaturesDialog.cpp
//  VOpenKey AI, Windows
//
#include "stdafx.h"
#include "FeaturesDialog.h"
#include "CaseBar.h"
#include "FeatureActions.h"
#include "FeatureTheme.h"
#include "FeatureWindows.h"
#include "FeatureStorage.h"
#include "../../../engine/Macro.h"
#include "../../../engine/MacroPresets.h"
#include "../../../engine/MiniJson.h"
#include "../../../engine/SmartSwitchKey.h"
#include "ShortcutField.h"
#include "AISettings.h"
#include "AISettingsDialog.h"
#include "DictionaryPalette.h"
#include "DictionaryService.h"
#include "DonationDialog.h"
#include "SnippetEditor.h"
#include "SnippetService.h"
#include "SuggestionController.h"
#include "SuggestionOptionsDialog.h"
#include <commdlg.h>
#include <set>

#pragma comment(lib, "comdlg32.lib")

extern int convertToolHotKey;

namespace {

const wchar_t kClassName[] = L"VOpenKeyAIFeatures";

enum {
    kIdCheckFirst = 300,     //check boxes: 300 + index in kChecks
    kIdShortcutFirst = 340,  //shortcut fields: 340 + index in kShortcuts
    kIdDictionaryFolder = 360,
    kIdReloadDictionary = 361,
    kIdForgetLearned = 362,
    kIdSnippetEditor = 363,
    kIdStatus = 364,
    kIdAISettings = 365,
    kIdMacroPresets = 366,
    kIdDonate = 367,
    kIdSuggestionOptions = 368,
    kIdDictionaryManager = 369,
    kIdExportConfig = 370,
    kIdImportConfig = 371
};

struct CheckSpec {
    const wchar_t* text;
    const wchar_t* tip;
    int* variable;
    const wchar_t* registryName;
    bool child;              //drawn indented, belongs to the check box above
};

//the registry name of a setting is the name of its variable, as everywhere in OpenKey (APP_SET_DATA)
const CheckSpec kChecks[] = {
    {L"Hiện thanh gợi ý từ khi gõ", L"Gợi ý từ đang gõ dở và từ tiếp theo; Tab chọn gợi ý đầu, Alt+1 đến Alt+5 chọn gợi ý khác.", &vSuggestEnabled, L"vSuggestEnabled", false},
    {L"Đoán từ tiếp theo sau dấu cách", NULL, &vSuggestNextWord, L"vSuggestNextWord", true},
    {L"Học các từ bạn hay gõ (lưu trên máy này)", NULL, &vSuggestLearn, L"vSuggestLearn", true},
    {L"Gợi ý cả từ ghép (gõ \"thietke\" ra \"thiết kế\")", NULL, &vSuggestCompounds, L"vSuggestCompounds", true},
    {L"Phím Tab chọn gợi ý đầu tiên", L"Tắt đi thì Tab là phím Tab bình thường; vẫn có thể chọn bằng Alt+1 đến Alt+5. Esc tắt thanh gợi ý.", &vSuggestTabAccepts, L"vSuggestTabAccepts", true},
    {L"Gõ tắt: chờ bạn chọn trên thanh gợi ý rồi mới thay", L"Gõ \"vn\" ở cuối \"example.com.vn\" sẽ không bị đổi thành chữ gõ tắt. Chỉ áp dụng với bảng mã Unicode.", &vMacroConfirm, L"vMacroConfirm", false},
    {L"Bật snippet", L"Mở bảng snippet bằng phím tắt, chọn rồi dán vào chỗ đang gõ.", &vSnippetsEnabled, L"vSnippetsEnabled", false},
    {L"Tự hiện danh sách đổi chữ hoa thường khi bôi đen chữ", L"Đọc vùng chọn bằng UI Automation, không dùng Ctrl+C và không đụng vào clipboard. Chỉ hiện khi chương trình cho phép đọc vùng chọn (Notepad, Word, trình duyệt...). Alt+1 đến Alt+9 chọn kiểu; nhấn phím tắt đổi chữ hoa thường để dùng thêm phím mũi tên và Enter.", &vCaseBarAuto, L"vCaseBarAuto", false},
};
const int kCheckCount = sizeof(kChecks) / sizeof(kChecks[0]);

struct ShortcutSpec {
    const wchar_t* label;
    int* variable;
    const wchar_t* registryName;
};

const ShortcutSpec kShortcuts[] = {
    {L"Phím tắt mở snippet", &vSnippetHotKey, L"vSnippetHotKey"},
    {L"Phím tắt đổi chữ hoa thường cho đoạn đang chọn", &vCaseBarHotKey, L"vCaseBarHotKey"},
    {L"Phím tắt khôi phục từ đang gõ", &vRestoreHotKey, L"vRestoreHotKey"},
    {L"Phím tắt tra từ điển", &vDictionaryHotKey, L"vDictionaryHotKey"},
};
const int kShortcutCount = sizeof(kShortcuts) / sizeof(kShortcuts[0]);

HWND g_window = NULL;
HWND g_checks[16];
HWND g_fields[8];
HWND g_status = NULL;
HWND g_aiShortcut = NULL;
HFONT g_font = NULL, g_boldFont = NULL;
HBRUSH g_backgroundBrush = NULL, g_fieldBrush = NULL;
int g_dpi = 96;

int px(int at96) {
    return FeatureTheme::scale(at96, g_dpi);
}

void setStatus(const std::wstring& text) {
    SetWindowTextW(g_status, text.c_str());
}

void refreshFields() {
    ShortcutField::refresh();
}

void refreshEnabled() {
    //the options of the bar only matter while the bar is on
    for (int i = 0; i < kCheckCount; i++) {
        if (kChecks[i].child)
            EnableWindow(g_checks[i], vSuggestEnabled != 0);
    }
}

void refreshChecks() {
    for (int i = 0; i < kCheckCount; i++)
        SendMessageW(g_checks[i], BM_SETCHECK, *kChecks[i].variable ? BST_CHECKED : BST_UNCHECKED, 0);
    refreshEnabled();
}

HWND control(const wchar_t* cls, const wchar_t* text, DWORD style, int x, int y, int w, int h, int id, DWORD exStyle = 0) {
    HWND c = CreateWindowExW(exStyle, cls, text, WS_CHILD | WS_VISIBLE | style, x, y, w, h, g_window, (HMENU)(INT_PTR)id,
                             GetModuleHandleW(NULL), NULL);
    SendMessageW(c, WM_SETFONT, (WPARAM)g_font, TRUE);
    return c;
}

void section(const wchar_t* title, int& y, int width) {
    y += px(8);
    HWND label = control(L"STATIC", title, 0, px(16), y, width - px(32), px(22), 0);
    SendMessageW(label, WM_SETFONT, (WPARAM)g_boldFont, TRUE);
    y += px(26);
}

void build() {
    int width = px(640);
    int y = px(12);
    int check = 0;

    section(L"Gợi ý từ khi gõ", y, width);
    for (; check < 6; check++) {
        int indent = kChecks[check].child ? px(40) : px(24);
        g_checks[check] = control(L"BUTTON", kChecks[check].text, WS_TABSTOP | BS_AUTOCHECKBOX, indent, y, width - indent - px(16),
                                  px(24), kIdCheckFirst + check);
        y += px(26);
    }
    int buttonWidth = px(170);
    control(L"BUTTON", L"Mở thư mục từ điển", WS_TABSTOP | BS_PUSHBUTTON, px(24), y + px(4), buttonWidth, px(28), kIdDictionaryFolder);
    control(L"BUTTON", L"Tải lại từ điển", WS_TABSTOP | BS_PUSHBUTTON, px(24) + buttonWidth + px(8), y + px(4), px(130), px(28), kIdReloadDictionary);
    control(L"BUTTON", L"Xoá từ đã học", WS_TABSTOP | BS_PUSHBUTTON, px(24) + buttonWidth + px(146), y + px(4), px(130), px(28), kIdForgetLearned);
    y += px(40);
    control(L"BUTTON", L"Thêm gõ tắt phổ biến (ko, dc, vs...)", WS_TABSTOP | BS_PUSHBUTTON, px(24), y, px(300), px(28), kIdMacroPresets);
    //on the same row, and the window is wider: it is as high as a small screen allows already
    control(L"BUTTON", L"Trong suốt và chương trình tự tắt...", WS_TABSTOP | BS_PUSHBUTTON, px(332), y, width - px(332) - px(24), px(28), kIdSuggestionOptions);
    y += px(40);

    section(L"Snippet", y, width);
    g_checks[check] = control(L"BUTTON", kChecks[check].text, WS_TABSTOP | BS_AUTOCHECKBOX, px(24), y, width - px(40), px(24), kIdCheckFirst + check);
    check++;
    y += px(28);
    int fieldWidth = px(190);
    control(L"STATIC", kShortcuts[0].label, 0, px(24), y + px(4), width - fieldWidth - px(56), px(22), 0);
    g_fields[0] = control(L"EDIT", L"", WS_TABSTOP | ES_READONLY | ES_CENTER, width - fieldWidth - px(16), y, fieldWidth, px(28), kIdShortcutFirst, WS_EX_CLIENTEDGE);
    y += px(36);
    control(L"BUTTON", L"Quản lý snippet...", WS_TABSTOP | BS_PUSHBUTTON, px(24), y, px(170), px(28), kIdSnippetEditor);
    y += px(40);

    section(L"Công cụ khi gõ và trợ lý AI", y, width);
    g_checks[check] = control(L"BUTTON", kChecks[check].text, WS_TABSTOP | BS_AUTOCHECKBOX, px(24), y, width - px(40), px(24), kIdCheckFirst + check);
    check++;
    y += px(28);
    for (int i = 1; i < kShortcutCount; i++) {
        control(L"STATIC", kShortcuts[i].label, 0, px(24), y + px(4), width - fieldWidth - px(56), px(22), 0);
        g_fields[i] = control(L"EDIT", L"", WS_TABSTOP | ES_READONLY | ES_CENTER, width - fieldWidth - px(16), y, fieldWidth, px(28),
                              kIdShortcutFirst + i, WS_EX_CLIENTEDGE);
        y += px(36);
    }
    for (int i = 0; i < kShortcutCount; i++)
        ShortcutField::attach(g_fields[i], kShortcuts[i].variable, kShortcuts[i].registryName, setStatus);
    control(L"STATIC", L"Phím tắt mở trợ lý AI (Cài đặt AI)", 0, px(24), y + px(4), width - fieldWidth - px(56), px(22), 0);
    g_aiShortcut = control(L"EDIT", L"", WS_TABSTOP | ES_READONLY | ES_CENTER, width - fieldWidth - px(16), y, fieldWidth, px(28), kIdShortcutFirst + 6, WS_EX_CLIENTEDGE);
    ShortcutField::attach(g_aiShortcut, &vAIHotKey, L"vAIHotKey", setStatus);
    y += px(36);
    control(L"BUTTON", L"Cài đặt AI...", WS_TABSTOP | BS_PUSHBUTTON, px(24), y, px(160), px(28), kIdAISettings);
    control(L"BUTTON", L"Quản lý bộ từ điển...", WS_TABSTOP | BS_PUSHBUTTON, px(192), y, px(176), px(28), kIdDictionaryManager);
    control(L"BUTTON", L"Ủng hộ VOpenKey AI...", WS_TABSTOP | BS_PUSHBUTTON, px(376), y, px(196), px(28), kIdDonate);
    y += px(36);
    control(L"BUTTON", L"Xuất cấu hình...", WS_TABSTOP | BS_PUSHBUTTON, px(24), y, px(160), px(28), kIdExportConfig);
    control(L"BUTTON", L"Nhập cấu hình...", WS_TABSTOP | BS_PUSHBUTTON, px(192), y, px(176), px(28), kIdImportConfig);
    y += px(36);
    //the check box of a setting that is the last of the list (snippet) is built above, the one of macros sits with the bar
    g_status = control(L"STATIC", L"", 0, px(16), y + px(4), width - px(32), px(40), kIdStatus);
    y += px(52);

    RECT frame = {0, 0, width, y};
    AdjustWindowRect(&frame, WS_CAPTION | WS_SYSMENU, FALSE);
    SetWindowPos(g_window, NULL, 0, 0, frame.right - frame.left, frame.bottom - frame.top, SWP_NOMOVE | SWP_NOZORDER);
}

//Adds the common abbreviations the user does not have yet; the ones the user has are never replaced
void addMacroPresets() {
    std::vector<vmacro::Preset> presets = vmacro::parsePresets(FeatureStorage::resourceText(IDR_MACRO_PRESETS));
    size_t added = 0;
    for (size_t i = 0; i < presets.size(); i++) {
        if (!hasMacro(presets[i].text) && addMacro(presets[i].text, presets[i].content))
            added++;
    }
    if (added > 0) {
        std::vector<Byte> data;
        getMacroSaveData(data);
        OpenKeyHelper::setRegBinary(_T("macroData"), data.data(), (int)data.size());
        setStatus(L"Đã thêm " + std::to_wstring(added) + L" gõ tắt. Xem và sửa ở \"Cấu hình gõ tắt...\" trong menu của biểu tượng khay.");
    } else {
        setStatus(L"Bạn đã có đủ các gõ tắt phổ biến rồi.");
    }
}

void exportConfig() {
    wchar_t file[MAX_PATH] = L"vopenkey-settings.json";
    static const wchar_t filter[] = L"Tệp cấu hình JSON (*.json)\0*.json\0Tất cả tệp (*.*)\0*.*\0";
    OPENFILENAMEW ofn = {sizeof(ofn)};
    ofn.hwndOwner = g_window;
    ofn.lpstrFilter = filter;
    ofn.lpstrFile = file;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrDefExt = L"json";
    ofn.lpstrTitle = L"Xuất cấu hình VOpenKey AI (không gồm API key)";
    ofn.Flags = OFN_PATHMUSTEXIST | OFN_OVERWRITEPROMPT | OFN_NOCHANGEDIR;
    if (!GetSaveFileNameW(&ofn))
        return;

    vjson::Value root = vjson::Value::object();
    root.set("schemaVersion", vjson::Value::number(1));
    root.set("platform", vjson::Value::string("windows"));

    vjson::Value typing = vjson::Value::object();
    typing.set("InputMethod", vjson::Value::number(vLanguage));
    typing.set("InputType", vjson::Value::number(vInputType));
    typing.set("CodeTable", vjson::Value::number(vCodeTable));
    typing.set("FreeMark", vjson::Value::number(vFreeMark));
    typing.set("Spelling", vjson::Value::number(vCheckSpelling));
    typing.set("ModernOrthography", vjson::Value::number(vUseModernOrthography));
    typing.set("QuickTelex", vjson::Value::number(vQuickTelex));
    typing.set("RestoreIfInvalidWord", vjson::Value::number(vRestoreIfWrongSpelling));
    typing.set("FixRecommendBrowser", vjson::Value::number(vFixRecommendBrowser));
    typing.set("UseMacro", vjson::Value::number(vUseMacro));
    typing.set("UseMacroInEnglishMode", vjson::Value::number(vUseMacroInEnglishMode));
    typing.set("SendKeyStepByStep", vjson::Value::number(vSendKeyStepByStep));
    typing.set("UseSmartSwitchKey", vjson::Value::number(vUseSmartSwitchKey));
    typing.set("UpperCaseFirstChar", vjson::Value::number(vUpperCaseFirstChar));
    typing.set("vTempOffSpelling", vjson::Value::number(vTempOffSpelling));
    typing.set("vAllowConsonantZFWJ", vjson::Value::number(vAllowConsonantZFWJ));
    typing.set("vQuickStartConsonant", vjson::Value::number(vQuickStartConsonant));
    typing.set("vQuickEndConsonant", vjson::Value::number(vQuickEndConsonant));
    typing.set("vRememberCode", vjson::Value::number(vRememberCode));
    typing.set("vOtherLanguage", vjson::Value::number(vOtherLanguage));
    typing.set("vTempOffOpenKey", vjson::Value::number(vTempOffOpenKey));
    typing.set("vAutoCapsMacro", vjson::Value::number(vAutoCapsMacro));
    root.set("typing", typing);

    vjson::Value shortcuts = vjson::Value::object();
    shortcuts.set("platform", vjson::Value::string("windows"));
    shortcuts.set("SwitchKeyStatus", vjson::Value::number(vSwitchKeyStatus));
    shortcuts.set("ConvertToolHotKey", vjson::Value::number(convertToolHotKey));
    shortcuts.set("SnippetHotKey", vjson::Value::number(vSnippetHotKey));
    shortcuts.set("RestoreHotKey", vjson::Value::number(vRestoreHotKey));
    shortcuts.set("AIHotKey", vjson::Value::number(vAIHotKey));
    shortcuts.set("CaseBarHotKey", vjson::Value::number(vCaseBarHotKey));
    shortcuts.set("DictionaryHotKey", vjson::Value::number(vDictionaryHotKey));
    root.set("shortcuts", shortcuts);

    vjson::Value suggestions = vjson::Value::object();
    suggestions.set("SuggestionEnabled", vjson::Value::number(vSuggestEnabled));
    suggestions.set("SuggestionNextWord", vjson::Value::number(vSuggestNextWord));
    suggestions.set("SuggestionLearn", vjson::Value::number(vSuggestLearn));
    suggestions.set("SuggestionCompounds", vjson::Value::number(vSuggestCompounds));
    suggestions.set("SuggestionTab", vjson::Value::number(vSuggestTabAccepts));
    suggestions.set("MacroConfirm", vjson::Value::number(vMacroConfirm));
    suggestions.set("SnippetsEnabled", vjson::Value::number(vSnippetsEnabled));
    suggestions.set("CaseBarAuto", vjson::Value::number(vCaseBarAuto));
    suggestions.set("SuggestionTransparencyPercent", vjson::Value::number(vSuggestTransparency));
    suggestions.set("SuggestionHoverTransparencyPercent", vjson::Value::number(vSuggestHoverTransparency));
    suggestions.set("SuggestionAppExclusionsEnabled", vjson::Value::boolean(vSuggestExclusionsEnabled != 0));
    vjson::Value excl = vjson::Value::array();
    std::vector<std::string> excluded = SuggestionController::excludedApps();
    for (size_t i = 0; i < excluded.size(); i++)
        excl.push(vjson::Value::string(excluded[i]));
    suggestions.set("SuggestionExcludedApps", excl);
    root.set("suggestions", suggestions);

    vjson::Value remembered = vjson::Value::array();
    std::vector<std::pair<std::string, int> > apps;
    getAllAppInputMethodStatus(apps);
    for (size_t i = 0; i < apps.size(); i++) {
        vjson::Value item = vjson::Value::object();
        item.set("id", vjson::Value::string(apps[i].first));
        item.set("value", vjson::Value::number(apps[i].second));
        remembered.push(item);
    }
    root.set("rememberedApps", remembered);

    // Non-sensitive AI settings only — NEVER export API keys from DPAPI store.
    vjson::Value ai = vjson::Value::object();
    ai.set("enabled", vjson::Value::number(vAIEnabled));
    ai.set("copySelection", vjson::Value::number(vAICopySelection));
    ai.set("provider", vjson::Value::string(AISettings::providerId()));
    vjson::Value providersObj = vjson::Value::object();
    const std::vector<vai::Provider>& allProviders = vai::providers();
    for (size_t i = 0; i < allProviders.size(); i++) {
        const vai::Provider& p = allProviders[i];
        vjson::Value pObj = vjson::Value::object();
        std::string url = AISettings::baseUrlFor(p);
        std::string model = AISettings::modelFor(p);
        std::string effort = AISettings::effortFor(p);
        if (!url.empty()) pObj.set("baseURL", vjson::Value::string(url));
        if (!model.empty()) pObj.set("model", vjson::Value::string(model));
        if (!effort.empty()) pObj.set("effort", vjson::Value::string(effort));
        providersObj.set(p.id, pObj);
    }
    ai.set("providers", providersObj);
    root.set("ai", ai);

    if (!FeatureStorage::writeFile(file, vjson::write(root, true))) {
        MessageBoxW(g_window, L"Không ghi được tệp cấu hình. Vui lòng kiểm tra quyền ghi ở thư mục đã chọn.",
                    L"Xuất cấu hình", MB_OK | MB_ICONERROR);
        return;
    }
    setStatus(L"Đã xuất cấu hình (không gồm API key).");
    MessageBoxW(g_window, L"Đã xuất cấu hình thành công.\nLưu ý: API key đã mã hoá bằng Windows DPAPI không được xuất trong tệp này.",
                L"Xuất cấu hình", MB_OK | MB_ICONINFORMATION);
}

void importConfig() {
    wchar_t file[MAX_PATH] = {0};
    static const wchar_t filter[] = L"Tệp cấu hình JSON (*.json)\0*.json\0Tất cả tệp (*.*)\0*.*\0";
    OPENFILENAMEW ofn = {sizeof(ofn)};
    ofn.hwndOwner = g_window;
    ofn.lpstrFilter = filter;
    ofn.lpstrFile = file;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrTitle = L"Nhập cấu hình VOpenKey AI";
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    if (!GetOpenFileNameW(&ofn))
        return;

    std::string raw;
    vjson::Value root;
    if (!FeatureStorage::readFile(file, raw) || !vjson::parse(raw, root) || !root.isObject()) {
        MessageBoxW(g_window, L"Tệp cấu hình bị hỏng hoặc không đúng định dạng JSON. Cấu hình hiện tại không thay đổi.",
                    L"Nhập cấu hình", MB_OK | MB_ICONERROR);
        return;
    }
    if (!root["schemaVersion"].isNumber() || (int)root["schemaVersion"].asNumber(0) != 1) {
        MessageBoxW(g_window, L"Phiên bản tệp cấu hình không được hỗ trợ (cần schemaVersion = 1). Cấu hình hiện tại không thay đổi.",
                    L"Nhập cấu hình", MB_OK | MB_ICONERROR);
        return;
    }

    std::wstring summary;
    if (root["typing"].isObject()) summary += L"• Tùy chọn bộ gõ & chính tả\n";
    if (root["shortcuts"].isObject()) {
        if (root["shortcuts"]["platform"].asString() == "windows")
            summary += L"• Phím tắt toàn cục\n";
        else
            summary += L"• Phím tắt (từ hệ điều hành khác — sẽ giữ nguyên phím tắt Windows)\n";
    }
    if (root["suggestions"].isObject()) summary += L"• Thanh gợi ý, độ trong suốt & danh sách tự tắt\n";
    if (root["rememberedApps"].isArray()) summary += L"• Danh sách ứng dụng đã ghi nhớ (Smart Switch Key)\n";
    if (root["ai"].isObject()) summary += L"• Tùy chọn AI (không gồm API key)\n";
    if (summary.empty()) {
        MessageBoxW(g_window, L"Tệp cấu hình không chứa mục cài đặt nào hợp lệ.", L"Nhập cấu hình", MB_OK | MB_ICONWARNING);
        return;
    }

    std::wstring question = L"Áp dụng các nhóm cấu hình sau từ tệp sao lưu?\n\n" + summary +
                            L"\nAPI key trên máy, danh sách gõ tắt và snippet sẽ được giữ nguyên.";
    if (MessageBoxW(g_window, question.c_str(), L"Nhập cấu hình", MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES)
        return;

    std::wstring warnings;
    const vjson::Value& typing = root["typing"];
    if (typing.isObject()) {
        auto applyInt = [&](const char* key, int& var, const wchar_t* regName) {
            if (typing[key].isNumber()) {
                var = (int)typing[key].asNumber(var);
                OpenKeyHelper::setRegInt(regName, var);
            }
        };
        applyInt("InputMethod", vLanguage, L"vLanguage");
        applyInt("InputType", vInputType, L"vInputType");
        applyInt("CodeTable", vCodeTable, L"vCodeTable");
        applyInt("FreeMark", vFreeMark, L"vFreeMark");
        applyInt("Spelling", vCheckSpelling, L"vCheckSpelling");
        applyInt("ModernOrthography", vUseModernOrthography, L"vUseModernOrthography");
        applyInt("QuickTelex", vQuickTelex, L"vQuickTelex");
        applyInt("RestoreIfInvalidWord", vRestoreIfWrongSpelling, L"vRestoreIfWrongSpelling");
        applyInt("FixRecommendBrowser", vFixRecommendBrowser, L"vFixRecommendBrowser");
        applyInt("UseMacro", vUseMacro, L"vUseMacro");
        applyInt("UseMacroInEnglishMode", vUseMacroInEnglishMode, L"vUseMacroInEnglishMode");
        applyInt("SendKeyStepByStep", vSendKeyStepByStep, L"vSendKeyStepByStep");
        applyInt("UseSmartSwitchKey", vUseSmartSwitchKey, L"vUseSmartSwitchKey");
        applyInt("UpperCaseFirstChar", vUpperCaseFirstChar, L"vUpperCaseFirstChar");
        applyInt("vTempOffSpelling", vTempOffSpelling, L"vTempOffSpelling");
        applyInt("vAllowConsonantZFWJ", vAllowConsonantZFWJ, L"vAllowConsonantZFWJ");
        applyInt("vQuickStartConsonant", vQuickStartConsonant, L"vQuickStartConsonant");
        applyInt("vQuickEndConsonant", vQuickEndConsonant, L"vQuickEndConsonant");
        applyInt("vRememberCode", vRememberCode, L"vRememberCode");
        applyInt("vOtherLanguage", vOtherLanguage, L"vOtherLanguage");
        applyInt("vTempOffOpenKey", vTempOffOpenKey, L"vTempOffOpenKey");
        applyInt("vAutoCapsMacro", vAutoCapsMacro, L"vAutoCapsMacro");
    }

    const vjson::Value& shortcuts = root["shortcuts"];
    if (shortcuts.isObject()) {
        if (shortcuts["platform"].asString() != "windows") {
            warnings += L"• Phím tắt từ hệ điều hành khác đã được bỏ qua để giữ nguyên phím tắt Windows.\n";
        } else {
            std::set<int> seen;
            struct HKMap { const char* key; int* var; const wchar_t* reg; const wchar_t* label; };
            HKMap maps[] = {
                {"SwitchKeyStatus", &vSwitchKeyStatus, L"vSwitchKeyStatus", L"Đổi ngôn ngữ"},
                {"ConvertToolHotKey", &convertToolHotKey, L"convertToolHotKey", L"Chuyển mã nhanh"},
                {"SnippetHotKey", &vSnippetHotKey, L"vSnippetHotKey", L"Mở Snippet"},
                {"RestoreHotKey", &vRestoreHotKey, L"vRestoreHotKey", L"Khôi phục từ"},
                {"AIHotKey", &vAIHotKey, L"vAIHotKey", L"Trợ lý AI"},
                {"CaseBarHotKey", &vCaseBarHotKey, L"vCaseBarHotKey", L"Đổi chữ hoa thường"},
                {"DictionaryHotKey", &vDictionaryHotKey, L"vDictionaryHotKey", L"Tra từ điển"},
            };
            for (size_t i = 0; i < sizeof(maps) / sizeof(maps[0]); i++) {
                if (!shortcuts.has(maps[i].key)) continue;
                if (!shortcuts[maps[i].key].isNumber()) {
                    warnings += std::wstring(L"• Bỏ qua phím tắt \"") + maps[i].label + L"\" vì giá trị không hợp lệ.\n";
                    continue;
                }
                int val = (int)shortcuts[maps[i].key].asNumber(0);
                if (val == 0) {
                    warnings += std::wstring(L"• Bỏ qua phím tắt \"") + maps[i].label + L"\" vì giá trị không hợp lệ.\n";
                    continue;
                }
                if (val != VOK_SHORTCUT_NONE && seen.count(val)) {
                    warnings += std::wstring(L"• Bỏ qua phím tắt \"") + maps[i].label + L"\" vì bị trùng với phím tắt khác.\n";
                    continue;
                }
                if (val != VOK_SHORTCUT_NONE)
                    seen.insert(val);
                FeatureActions::saveHotKey(maps[i].var, maps[i].reg, val);
            }
        }
    }

    const vjson::Value& suggestions = root["suggestions"];
    if (suggestions.isObject()) {
        auto applySug = [&](const char* key, int& var, const wchar_t* regName) {
            if (suggestions[key].isNumber()) {
                var = (int)suggestions[key].asNumber(var);
                OpenKeyHelper::setRegInt(regName, var);
            }
        };
        applySug("SuggestionEnabled", vSuggestEnabled, L"vSuggestEnabled");
        applySug("SuggestionNextWord", vSuggestNextWord, L"vSuggestNextWord");
        applySug("SuggestionLearn", vSuggestLearn, L"vSuggestLearn");
        applySug("SuggestionCompounds", vSuggestCompounds, L"vSuggestCompounds");
        applySug("SuggestionTab", vSuggestTabAccepts, L"vSuggestTabAccepts");
        applySug("MacroConfirm", vMacroConfirm, L"vMacroConfirm");
        applySug("SnippetsEnabled", vSnippetsEnabled, L"vSnippetsEnabled");
        applySug("CaseBarAuto", vCaseBarAuto, L"vCaseBarAuto");
        if (suggestions["SuggestionTransparencyPercent"].isNumber())
            SuggestionController::setTransparency((int)suggestions["SuggestionTransparencyPercent"].asNumber(0));
        if (suggestions["SuggestionHoverTransparencyPercent"].isNumber())
            SuggestionController::setHoverTransparency((int)suggestions["SuggestionHoverTransparencyPercent"].asNumber(85));
        if (suggestions["SuggestionAppExclusionsEnabled"].isBool())
            SuggestionController::setExclusionsEnabled(suggestions["SuggestionAppExclusionsEnabled"].asBool(true));
        if (suggestions["SuggestionExcludedApps"].isArray()) {
            std::vector<std::string> apps;
            const std::vector<vjson::Value>& arr = suggestions["SuggestionExcludedApps"].items();
            for (size_t i = 0; i < arr.size(); i++) {
                if (arr[i].isString() && !arr[i].asString().empty())
                    apps.push_back(arr[i].asString());
            }
            SuggestionController::setExcludedApps(apps);
        }
    }

    const vjson::Value& remembered = root["rememberedApps"];
    if (remembered.isArray()) {
        const std::vector<vjson::Value>& arr = remembered.items();
        for (size_t i = 0; i < arr.size(); i++) {
            if (!arr[i].isObject()) continue;
            std::string id = arr[i]["id"].asString();
            if (!id.empty() && arr[i]["value"].isNumber())
                setAppInputMethodStatus(id, (int)arr[i]["value"].asNumber(0));
        }
        saveSmartSwitchKeyData();
    }

    const vjson::Value& ai = root["ai"];
    if (ai.isObject()) {
        if (ai["enabled"].isNumber()) {
            vAIEnabled = (int)ai["enabled"].asNumber(vAIEnabled);
            OpenKeyHelper::setRegInt(L"vAIEnabled", vAIEnabled);
        }
        if (ai["copySelection"].isNumber()) {
            vAICopySelection = (int)ai["copySelection"].asNumber(vAICopySelection);
            OpenKeyHelper::setRegInt(L"vAICopySelection", vAICopySelection);
        }
        if (ai["provider"].isString() && !ai["provider"].asString().empty())
            AISettings::setProviderId(ai["provider"].asString());
        const vjson::Value& providersObj = ai["providers"];
        if (providersObj.isObject()) {
            const std::vector<vai::Provider>& allProviders = vai::providers();
            for (size_t i = 0; i < allProviders.size(); i++) {
                const vai::Provider& p = allProviders[i];
                const vjson::Value& cfg = providersObj[p.id];
                if (!cfg.isObject()) continue;
                if (cfg["baseURL"].isString())
                    AISettings::setBaseUrl(p, cfg["baseURL"].asString());
                if (cfg["model"].isString())
                    AISettings::setModel(p, cfg["model"].asString());
                if (cfg["effort"].isString())
                    AISettings::setEffort(p, cfg["effort"].asString());
            }
        }
    }

    refreshChecks();
    refreshFields();
    SuggestionController::applySettings();
    setStatus(L"Đã khôi phục cấu hình từ tệp sao lưu.");
    std::wstring doneMsg = warnings.empty()
        ? L"Đã khôi phục cấu hình thành công."
        : L"Đã khôi phục cấu hình.\n\nLưu ý:\n" + warnings;
    MessageBoxW(g_window, doneMsg.c_str(), L"Nhập cấu hình", MB_OK | MB_ICONINFORMATION);
}

void changeCheck(int index) {
    const CheckSpec& spec = kChecks[index];
    int value = SendMessageW(g_checks[index], BM_GETCHECK, 0, 0) == BST_CHECKED ? 1 : 0;
    *spec.variable = value;
    OpenKeyHelper::setRegInt(spec.registryName, value);
    refreshEnabled();
    SuggestionController::applySettings();
    if (spec.variable == &vCaseBarAuto && !value)
        CaseBar::hide(); //switched off: a list that is up goes away
}

LRESULT CALLBACK windowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_ERASEBKGND: {
        RECT client;
        GetClientRect(window, &client);
        FillRect((HDC)wParam, &client, g_backgroundBrush);
        return 1;
    }
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLORBTN: {
        FeatureTheme::Colors theme = FeatureTheme::colors();
        SetTextColor((HDC)wParam, GetDlgCtrlID((HWND)lParam) == kIdStatus ? theme.secondaryText : theme.text);
        SetBkColor((HDC)wParam, theme.background);
        return (LRESULT)g_backgroundBrush;
    }
    case WM_CTLCOLOREDIT: {
        FeatureTheme::Colors theme = FeatureTheme::colors();
        SetTextColor((HDC)wParam, theme.text);
        SetBkColor((HDC)wParam, theme.field);
        return (LRESULT)g_fieldBrush;
    }
    case WM_SETTINGCHANGE:
    case WM_THEMECHANGED:
        if (FeatureTheme::isThemeChangeMessage(message, lParam)) {
            FeatureTheme::Colors theme = FeatureTheme::colors();
            if (g_backgroundBrush) DeleteObject(g_backgroundBrush);
            if (g_fieldBrush) DeleteObject(g_fieldBrush);
            g_backgroundBrush = CreateSolidBrush(theme.background);
            g_fieldBrush = CreateSolidBrush(theme.field);
            FeatureTheme::applyWindowTheme(window);
            RedrawWindow(window, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_FRAME);
        }
        return 0;
    case WM_COMMAND: {
        int id = LOWORD(wParam);
        if (id >= kIdCheckFirst && id < kIdCheckFirst + kCheckCount && HIWORD(wParam) == BN_CLICKED) {
            changeCheck(id - kIdCheckFirst);
        } else if (id == kIdDictionaryFolder) {
            SuggestionController::openDictionaryFolder();
        } else if (id == kIdReloadDictionary) {
            SuggestionController::reloadDictionaries();
            setStatus(L"Đã tải lại từ điển.");
        } else if (id == kIdForgetLearned) {
            if (MessageBoxW(window, L"Xoá hết các từ VOpenKey AI đã học từ cách bạn gõ? Việc này không hoàn tác được.",
                            L"Xoá từ đã học", MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) == IDYES) {
                SuggestionController::forgetLearnedWords();
                setStatus(L"Đã xoá các từ đã học.");
            }
        } else if (id == kIdSuggestionOptions) {
            SuggestionOptionsDialog::show();
        } else if (id == kIdMacroPresets) {
            addMacroPresets();
        } else if (id == kIdAISettings) {
            AISettingsDialog::show();
        } else if (id == kIdDictionaryManager) {
            DictionaryPalette::showManager();
        } else if (id == kIdSnippetEditor) {
            SnippetEditor::show();
        } else if (id == kIdDonate) {
            DonationDialog::show();
        } else if (id == kIdExportConfig) {
            exportConfig();
        } else if (id == kIdImportConfig) {
            importConfig();
        } else if (id == IDCANCEL) {
            ShowWindow(window, SW_HIDE);
        }
        return 0;
    }
    case WM_CLOSE:
        ShowWindow(window, SW_HIDE);
        return 0;
    case WM_DESTROY:
        FeatureWindows::unregisterDialog(window);
        g_window = NULL;
        return 0;
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

bool create() {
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
    if (g_boldFont) DeleteObject(g_boldFont);
    if (g_backgroundBrush) DeleteObject(g_backgroundBrush);
    if (g_fieldBrush) DeleteObject(g_fieldBrush);
    FeatureTheme::Colors theme = FeatureTheme::colors();
    g_font = FeatureTheme::font(10, g_dpi);
    g_boldFont = FeatureTheme::font(10, g_dpi, true);
    g_backgroundBrush = CreateSolidBrush(theme.background);
    g_fieldBrush = CreateSolidBrush(theme.field);

    g_window = CreateWindowExW(0, kClassName, L"Gợi ý, snippet và công cụ - VOpenKey AI", WS_CAPTION | WS_SYSMENU | WS_CLIPCHILDREN,
                               CW_USEDEFAULT, CW_USEDEFAULT, px(560), px(600), NULL, NULL, instance, NULL);
    if (!g_window)
        return false;
    FeatureTheme::applyWindowTheme(g_window);
    FeatureWindows::registerDialog(g_window);
    build();
    return true;
}

} // namespace

namespace FeaturesDialog {

bool isVisible() {
    return g_window && IsWindowVisible(g_window);
}

bool isRecordingShortcut() {
    return ShortcutField::isRecording();
}

void show() {
    if (!create())
        return;
    refreshChecks();
    refreshFields();
    setStatus(L"");
    ShowWindow(g_window, SW_SHOWNORMAL);
    SetForegroundWindow(g_window);
}

} // namespace FeaturesDialog

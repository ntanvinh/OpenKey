//
//  AIAssistant.cpp
//  VOpenKey AI, Windows
//
#include "stdafx.h"
#include "AIAssistant.h"
#include "AIAgentRunner.h"
#include "AIClient.h"
#include "AISettings.h"
#include "AISettingsDialog.h"
#include "AIText.h"
#include "AIPresetManager.h"
#include "../../../engine/AIPresets.h"
#include "FeatureIds.h"
#include "FeatureStorage.h"
#include "FeatureTheme.h"
#include "FeatureWindows.h"
#include "TextInserter.h"
#include "PictureFile.h"
#include "../../../engine/AIAgent.h"
#include <shlwapi.h>
#include <algorithm>
#include <ctime>
#include <set>

#pragma comment(lib, "shlwapi.lib")

namespace {

const wchar_t kClassName[] = L"VOpenKeyAIAssistant";
const wchar_t kPictureClassName[] = L"VOpenKeyAIPicture";

enum {
    kIdProvider = 401,
    kIdModel,
    kIdAgentModel,
    kIdEffort,
    kIdFaster,
    kIdSettings,
    kIdContext,
    kIdInput,
    kIdAsk,
    kIdStatus,
    kIdOutput,
    kIdInsert,
    kIdCopy,
    kIdImage,
    kIdSavePicture,
    kIdRevealPicture,
    kIdContinue,
    kIdPrevResult,
    kIdPicture,
    kIdLabelInput,
    kIdLabelOutput,
    kIdPresetCaption,
    kIdGroupFirst = 500,         //one tab for each group of the conversions
    kIdSizeCaption = 520,
    kIdSize,                     //the menu of the ready-made sizes of the picture
    kIdCustomize,
    kIdPresetFirst = 600         //one button for each of g_buttonPresets (up to 25 + 10 pinned + 50 of the user)
};

enum State { Idle, Generating, Done, Failed };

const UINT_PTR kTimerSeconds = 1;
const UINT kMessageTogglePin = WM_APP + 81;   //wParam: an index of g_buttonPresets. Posted: the button it comes from is made again by it.

HWND g_window = NULL;
HWND g_provider, g_model, g_agentModel = NULL, g_effort = NULL, g_faster = NULL, g_settings, g_context, g_input, g_ask, g_status, g_output, g_insert, g_copy, g_labelInput, g_labelOutput;
//a picture made by Codex: the button, the view that takes the place of the answer box, and what can be done with it
HWND g_image, g_pictureView, g_savePicture, g_revealPicture;
HWND g_continue = NULL, g_prevResult = NULL;
PictureFile::Picture g_picture;
bool g_imageRequest = false;          //the request that is going on is for a picture
HFONT g_font = NULL, g_boldFont = NULL;
HBRUSH g_fieldBrush = NULL, g_backgroundBrush = NULL;
int g_dpi = 96;

HWND g_target = NULL;                 //the program that had the keyboard when the window opened
bool g_hadSelection = false;
State g_state = Idle;
unsigned g_request = 0;
std::wstring g_result;                //what the service wrote, line breaks as LF
std::wstring g_previousResult;        //1-step undo before regenerating, cleared when window closes
bool g_updatingOutput = false;
std::wstring g_failure;
time_t g_started = 0;
bool g_pendingOpen = false;

//the ready-made conversions (engine/AIPresets.h): a row of buttons under the box
vpreset::Presets g_presets;
//what each button applies: the ready-made conversions in the order of engine/ai/ai-presets.json, then what the tab "Yêu thích" has (the pinned
//ones, which have a second button there, and those of the user: AIPresetManager)
std::vector<vpreset::Preset> g_buttonPresets;
HWND g_customize = NULL, g_presetTip = NULL;
int g_customizeWidth = 0;
HWND g_presetCaption = NULL;
std::vector<HWND> g_presetButtons;
std::vector<int> g_presetWidths;
std::vector<std::wstring> g_presetTips;
int g_presetCaptionWidth = 0;
int g_activePreset = -1;              //the one (an index of g_buttonPresets) that the next "Tạo" applies; -1 none. Cleared when the text is edited and when the window opens.
//the tabs of the conversions ("Yêu thích" when it has something, then one for each group of the file) and the buttons of the selected one; the
//ready-made sizes of the picture
const char kFavoriteGroup[] = "favorite";
std::vector<vpreset::Group> g_groups;
std::vector<HWND> g_groupButtons;
std::vector<int> g_groupWidths;
std::vector<int> g_presetGroups;      //for each button of a conversion, the index of its tab
int g_activeGroup = 0;
HWND g_sizeCaption = NULL, g_sizeCombo = NULL;
std::vector<int> g_sizeRows;          //for each row of the menu of sizes: the index in vpreset::Presets::imageSizes, -1 for "Tự chọn", -2 for the title of a group
int g_chosenSize = -1;                //the size chosen in the menu (an index of imageSizes), -1 when the AI chooses
int g_requestedSize = -1;             //the size that the picture of this request, or of the last one, is cut to
std::wstring g_fittedPath;            //the file of the picture that was cut to a size (made by PictureFile::fitToSize); deleted with the picture
bool g_poemRequest = false;           //the request that is going on is for a poem: its rhymes and syllables are the AI's word, not checked here
bool g_hintShown = false;             //the status line asks for a text: it goes as soon as one is typed
std::vector<std::string> g_agentModelValues;
std::vector<std::string> g_effortValues;
bool g_fillingAgent = false;
std::wstring g_slowLevelName;
std::set<std::string> g_modelsRequested;
unsigned g_modelsRequest = 0;

int px(int at96) {
    return FeatureTheme::scale(at96, g_dpi);
}

std::wstring textOf(HWND control) {
    int length = GetWindowTextLengthW(control);
    std::wstring text((size_t)length + 1, L'\0');
    GetWindowTextW(control, &text[0], length + 1);
    text.resize((size_t)length);
    return text;
}

//the edit boxes of Windows want CR LF, the services and the clipboard LF
std::wstring fromEdit(const std::wstring& text) {
    std::wstring result;
    for (size_t i = 0; i < text.size(); i++) {
        if (text[i] == L'\r' && i + 1 < text.size() && text[i + 1] == L'\n')
            continue;
        result += text[i];
    }
    return result;
}

std::wstring toEdit(const std::wstring& text) {
    std::wstring result;
    for (size_t i = 0; i < text.size(); i++) {
        if (text[i] == L'\n' && (i == 0 || text[i - 1] != L'\r'))
            result += L'\r';
        result += text[i];
    }
    return result;
}

void setOutputText(const std::wstring& text) {
    g_updatingOutput = true;
    SetWindowTextW(g_output, text.c_str());
    g_updatingOutput = false;
}

void appendOutput(const std::wstring& piece) {
    std::wstring edit = toEdit(piece);
    g_updatingOutput = true;
    SendMessageW(g_output, EM_SETSEL, (WPARAM)-1, (LPARAM)-1);
    SendMessageW(g_output, EM_REPLACESEL, FALSE, (LPARAM)edit.c_str());
    g_updatingOutput = false;
}

//the providers in the order of the rows of the box: uninstalled Agent CLIs are omitted (same as AISettingsDialog)
std::vector<size_t> g_providerRows;

const vai::Provider& chosenProvider() {
    int row = (int)SendMessageW(g_provider, CB_GETCURSEL, 0, 0);
    const std::vector<vai::Provider>& all = vai::providers();
    return row >= 0 && (size_t)row < g_providerRows.size() ? all[g_providerRows[(size_t)row]] : AISettings::provider();
}

void fillProviders() {
    SendMessageW(g_provider, CB_RESETCONTENT, 0, 0);
    const std::vector<vai::Provider>& all = vai::providers();
    std::string current = AISettings::providerId();
    g_providerRows.clear();
    int select = 0;
    for (size_t i = 0; i < all.size(); i++) {
        const vai::agent::Agent* program = vai::agent::find(all[i].id);
        if (program != NULL && all[i].id != current &&
            AIAgentRunner::findProgram(*program, utf8ToWideString(AISettings::programFor(all[i]))).empty())
            continue;
        g_providerRows.push_back(i);
        std::wstring name = AIText::displayName(all[i]);
        if (!AISettings::isReady(all[i]))
            name += L" - chưa cài đặt";
        SendMessageW(g_provider, CB_ADDSTRING, 0, (LPARAM)name.c_str());
        if (all[i].id == current)
            select = (int)g_providerRows.size() - 1;
    }
    if (!g_providerRows.empty())
        SendMessageW(g_provider, CB_SETCURSEL, select, 0);
}

std::wstring nameOfEffort(const std::string& effort) {
    if (effort == "none") return L"Không suy nghĩ";
    if (effort == "minimal") return L"Tối thiểu";
    if (effort == "low") return L"Thấp";
    if (effort == "medium") return L"Trung bình";
    if (effort == "high") return L"Cao";
    if (effort == "xhigh") return L"Rất cao";
    if (effort == "max") return L"Tối đa";
    if (effort == "ultra") return L"Siêu cao";
    return utf8ToWideString(effort);
}

bool isFastEffort(const std::string& effort) {
    return effort == "none" || effort == "minimal" || effort == "low";
}

void layout();

void showModel() {
    const vai::Provider& provider = chosenProvider();
    const vai::agent::Agent* agent = vai::agent::find(provider.id);
    if (agent != NULL) {
        ShowWindow(g_model, SW_HIDE);
        ShowWindow(g_agentModel, SW_SHOW);
        ShowWindow(g_effort, SW_SHOW);

        std::vector<vai::agent::Model> models = AIAgentRunner::knownModels(*agent);
        std::string savedModel = AISettings::modelFor(provider);
        std::string savedEffort = AISettings::effortFor(provider);

        g_fillingAgent = true;
        SendMessageW(g_agentModel, CB_RESETCONTENT, 0, 0);
        g_agentModelValues.clear();
        if (agent->kind != vai::agent::Kind::Claude) {
            g_agentModelValues.push_back("");
            SendMessageW(g_agentModel, CB_ADDSTRING, 0, (LPARAM)L"Tự chọn (model nhẹ)");
        }
        size_t selectModel = 0;
        bool foundModel = savedModel.empty();
        for (size_t i = 0; i < models.size(); i++) {
            g_agentModelValues.push_back(models[i].id);
            std::wstring label = utf8ToWideString(models[i].name.empty() ? models[i].id : models[i].name);
            SendMessageW(g_agentModel, CB_ADDSTRING, 0, (LPARAM)label.c_str());
            if (!savedModel.empty() && models[i].id == savedModel) {
                selectModel = g_agentModelValues.size() - 1;
                foundModel = true;
            }
        }
        if (!foundModel) {
            g_agentModelValues.push_back(savedModel);
            SendMessageW(g_agentModel, CB_ADDSTRING, 0, (LPARAM)utf8ToWideString(savedModel).c_str());
            selectModel = g_agentModelValues.size() - 1;
        }
        SendMessageW(g_agentModel, CB_SETCURSEL, (WPARAM)selectModel, 0);

        std::string used = vai::agent::modelToPass(*agent, savedModel, models);
        const vai::agent::Model* known = used.empty() ? NULL : vai::agent::findModel(models, used);
        std::vector<std::string> levels = known != NULL && !known->efforts.empty() ? known->efforts : vai::agent::commonEfforts();

        SendMessageW(g_effort, CB_RESETCONTENT, 0, 0);
        g_effortValues.clear();
        g_effortValues.push_back("");
        SendMessageW(g_effort, CB_ADDSTRING, 0, (LPARAM)L"Tự động (nhanh)");
        for (size_t i = 0; i < levels.size(); i++) {
            g_effortValues.push_back(levels[i]);
            SendMessageW(g_effort, CB_ADDSTRING, 0, (LPARAM)nameOfEffort(levels[i]).c_str());
        }
        g_effortValues.push_back(vai::agent::kEffortProgramDefault);
        SendMessageW(g_effort, CB_ADDSTRING, 0, (LPARAM)L"Mặc định CLI");

        size_t selectEffort = 0;
        for (size_t i = 0; i < g_effortValues.size(); i++) {
            if (g_effortValues[i] == savedEffort) {
                selectEffort = i;
                break;
            }
        }
        SendMessageW(g_effort, CB_SETCURSEL, (WPARAM)selectEffort, 0);
        g_fillingAgent = false;

        if (models.empty() && agent->kind != vai::agent::Kind::Claude && g_modelsRequested.find(provider.id) == g_modelsRequested.end()) {
            vai::Config config;
            std::wstring reason;
            if (AISettings::configurationFor(provider, false, config, reason)) {
                g_modelsRequested.insert(provider.id);
                g_modelsRequest = AIAgentRunner::listModels(config, g_window, reason);
            }
        }
        layout();
        return;
    }

    ShowWindow(g_agentModel, SW_HIDE);
    ShowWindow(g_effort, SW_HIDE);
    ShowWindow(g_model, SW_SHOW);
    std::wstring model = utf8ToWideString(AISettings::modelFor(provider));
    SetWindowTextW(g_model, model.empty() ? L"" : (L"Model: " + model).c_str());
    layout();
}

void setStatus(const std::wstring& text) {
    g_hintShown = false;
    SetWindowTextW(g_status, text.c_str());
}

//the window asks for a text: the line is taken back when the user types one, so that it does not stay under a box that is no longer empty
void setHint(const std::wstring& text) {
    setStatus(text);
    g_hintShown = true;
}

//a request of only blanks asks for nothing
bool hasText() {
    std::wstring text = textOf(g_input);
    for (size_t i = 0; i < text.size(); i++) {
        if (!(text[i] == L' ' || text[i] == L'\n' || text[i] == L'\t' || text[i] == L'\r'))
            return true;
    }
    return false;
}

//a button of a conversion is down while it is the one that applies, and works when there is a text to convert and no answer on its way
void updatePresetButtons() {
    bool enabled = hasText() && g_state != Generating;
    std::string active = g_activePreset >= 0 ? g_buttonPresets[(size_t)g_activePreset].id : std::string();
    for (size_t i = 0; i < g_presetButtons.size(); i++) {
        EnableWindow(g_presetButtons[i], enabled);
        SendMessageW(g_presetButtons[i], BM_SETCHECK, g_buttonPresets[i].id == active ? BST_CHECKED : BST_UNCHECKED, 0);
    }
}

bool hasPicture() {
    return !g_picture.empty();
}

void updateButtons() {
    bool generating = g_state == Generating;
    SetWindowTextW(g_ask, generating ? L"Dừng (Esc)" : (!g_result.empty() && !hasPicture() ? L"Tạo lại (Ctrl+Enter)" : L"Tạo (Ctrl+Enter)"));
    bool haveResult = !g_result.empty() || hasPicture();
    bool canEditOutput = (g_state == Done) && !g_result.empty() && !hasPicture();
    SendMessageW(g_output, EM_SETREADONLY, canEditOutput ? FALSE : TRUE, 0);
    if (g_continue)
        ShowWindow(g_continue, (!generating && !hasPicture() && !g_result.empty()) ? SW_SHOW : SW_HIDE);
    if (g_prevResult)
        ShowWindow(g_prevResult, (!generating && !hasPicture() && !g_previousResult.empty()) ? SW_SHOW : SW_HIDE);
    EnableWindow(g_insert, haveResult && !generating);
    EnableWindow(g_copy, haveResult && !generating);
    EnableWindow(g_provider, !generating);
    if (g_agentModel) EnableWindow(g_agentModel, !generating);
    if (g_effort) EnableWindow(g_effort, !generating);
    //only Codex makes pictures, and the menu of the sizes goes with the button
    bool canImage = !generating && AISettings::canMakeImages(chosenProvider());
    EnableWindow(g_image, canImage);
    EnableWindow(g_sizeCombo, canImage);
    updatePresetButtons();
}

void showFailure(const std::wstring& message) {
    g_state = Failed;
    g_failure = message;
    setStatus(message);
    updateButtons();
}

void tickSeconds() {
    if (g_state != Generating)
        return;
    int seconds = (int)(time(NULL) - g_started);
    if (g_imageRequest) {
        setStatus(seconds < 2 ? L"Đang tạo ảnh..." : L"Đang tạo ảnh... " + std::to_wstring(seconds) + L" giây (thường 20 đến 40 giây)");
        return;
    }
    bool slow = !g_slowLevelName.empty() && seconds >= 8;
    std::wstring text = seconds < 2 ? L"Đang tạo..." : L"Đang tạo... " + std::to_wstring(seconds) + L" giây";
    if (slow) {
        text += L" · Mức \"" + g_slowLevelName + L"\" suy nghĩ kỹ nên chậm hơn mức Thấp.";
        if (g_faster && !IsWindowVisible(g_faster)) {
            ShowWindow(g_faster, SW_SHOW);
            layout();
        }
    }
    setStatus(text);
}

void selectGroup(int index);

//the answer box shows again where the picture was
void forgetPicture() {
    g_picture = PictureFile::Picture();
    PictureFile::deleteFitted(g_fittedPath);          //the cut picture is a file of ours in the temporary folder
    g_fittedPath.clear();
    g_imageRequest = false;
    if (g_window) {
        ShowWindow(g_pictureView, SW_HIDE);
        ShowWindow(g_savePicture, SW_HIDE);
        ShowWindow(g_revealPicture, SW_HIDE);
        ShowWindow(g_output, SW_SHOW);
    }
}

void clearTexts() {
    g_result.clear();
    g_previousResult.clear();
    g_failure.clear();
    forgetPicture();
    if (g_window) {
        SetWindowTextW(g_input, L"");
        setOutputText(L"");
        SendMessageW(g_input, EM_EMPTYUNDOBUFFER, 0, 0);
        SendMessageW(g_output, EM_EMPTYUNDOBUFFER, 0, 0);
    }
}

void stopRequest() {
    if (g_request) {
        AIClient::cancel(g_request);
        g_request = 0;
    }
    g_slowLevelName.clear();
    if (g_faster && IsWindowVisible(g_faster)) {
        ShowWindow(g_faster, SW_HIDE);
        layout();
    }
    KillTimer(g_window, kTimerSeconds);
}

void ask() {
    if (g_state == Generating)
        return;
    std::wstring prompt = fromEdit(textOf(g_input));
    if (!hasText()) {
        setHint(g_activePreset >= 0 ? L"Hãy nhập hoặc dán đoạn văn cần chuyển đổi trước."
                                    : L"Hãy gõ yêu cầu trước, ví dụ \"Viết email xin nghỉ phép\".");
        SetFocus(g_input);
        return;
    }
    const vai::Provider& provider = chosenProvider();
    AISettings::setProviderId(provider.id);
    vai::Config config;
    std::wstring reason;
    if (!AISettings::configurationFor(provider, true, config, reason)) {
        showFailure(reason);
        return;
    }
    if (!hasPicture() && !g_result.empty())
        g_previousResult = g_result;
    g_result.clear();
    setOutputText(L"");
    SendMessageW(g_output, EM_EMPTYUNDOBUFFER, 0, 0);
    forgetPicture();
    g_started = time(NULL);
    //a conversion that was chosen goes in front of the text; it is not written in the box, the button that is down says which one it is
    std::string request = wideStringToUtf8(prompt);
    g_poemRequest = false;
    if (g_activePreset >= 0 && (size_t)g_activePreset < g_buttonPresets.size()) {
        const vpreset::Preset& preset = g_buttonPresets[(size_t)g_activePreset];
        request = vpreset::buildPrompt(g_presets, preset, request);
        g_poemRequest = preset.poem;
    }
    unsigned id = AIClient::generate(config, request, g_window, reason);
    if (id == 0) {
        showFailure(reason);
        return;
    }
    g_request = id;
    g_state = Generating;
    g_slowLevelName.clear();
    const vai::agent::Agent* agent = vai::agent::find(provider.id);
    if (agent != NULL) {
        std::vector<vai::agent::Model> models = AIAgentRunner::knownModels(*agent);
        std::string savedModel = AISettings::modelFor(provider);
        std::string savedEffort = AISettings::effortFor(provider);
        std::string modelArg, effortArg;
        vai::agent::resolve(*agent, savedModel, savedEffort, models, modelArg, effortArg);
        std::string effective = effortArg;
        if (savedEffort == vai::agent::kEffortProgramDefault) {
            const vai::agent::Model* known = modelArg.empty() ? NULL : vai::agent::findModel(models, modelArg);
            effective = (known != NULL && !known->defaultEffort.empty()) ? known->defaultEffort : "medium";
        }
        if (!effective.empty() && !isFastEffort(effective))
            g_slowLevelName = nameOfEffort(effective);
    }
    if (g_faster && IsWindowVisible(g_faster)) {
        ShowWindow(g_faster, SW_HIDE);
        layout();
    }
    setStatus(L"Đang tạo...");
    updateButtons();
    SetTimer(g_window, kTimerSeconds, 1000, NULL);
}

void askAgainFaster() {
    const vai::Provider& provider = chosenProvider();
    AISettings::setEffort(provider, "");
    stopRequest();
    g_state = g_result.empty() ? Idle : Done;
    showModel();
    ask();
}

//Asks Codex for a picture of what the box describes. Its imagegen skill has to be named in the request, or the picture is a poor one: the sentence
//(Settings > AI) does it. The file is kept by Codex in its own folder.
void askForImage() {
    if (g_state == Generating)
        return;
    if (!hasText()) {
        setHint(L"Hãy mô tả bức ảnh bạn muốn trước.");
        SetFocus(g_input);
        return;
    }
    const vai::Provider& provider = chosenProvider();
    if (!AISettings::canMakeImages(provider)) {
        showFailure(L"Chỉ tạo được ảnh khi dùng Codex CLI. Chọn Codex CLI ở ô dịch vụ phía trên (và cài đặt chương trình trong Cài đặt AI).");
        return;
    }
    g_activePreset = -1; //a picture is made from the description in the box, not from a conversion
    updatePresetButtons();
    //what is chosen now: the menu may be changed while the picture is made
    g_requestedSize = g_chosenSize >= 0 && (size_t)g_chosenSize < g_presets.imageSizes.size() ? g_chosenSize : -1;
    const vpreset::ImageSize* size = g_requestedSize >= 0 ? &g_presets.imageSizes[(size_t)g_requestedSize] : NULL;
    AISettings::setProviderId(provider.id);
    vai::Config config;
    std::wstring reason;
    if (!AISettings::configurationFor(provider, false, config, reason)) {
        showFailure(reason);
        return;
    }
    g_previousResult.clear();
    g_result.clear();
    setOutputText(L"");
    SendMessageW(g_output, EM_EMPTYUNDOBUFFER, 0, 0);
    forgetPicture();
    g_started = time(NULL);
    std::string request = vai::agent::imagePromptForRequest(vpreset::buildImageRequest(g_presets, size, wideStringToUtf8(fromEdit(textOf(g_input)))),
                                                            AISettings::imagePrompt());
    unsigned id = AIClient::generateImage(config, request, g_window, reason);
    if (id == 0) {
        showFailure(reason);
        return;
    }
    g_imageRequest = true;
    g_request = id;
    g_state = Generating;
    setStatus(size != NULL ? L"Đang tạo ảnh " + utf8ToWideString(vpreset::imageSizeLabel(*size)) + L"..." : std::wstring(L"Đang tạo ảnh..."));
    updateButtons();
    SetTimer(g_window, kTimerSeconds, 1000, NULL);
}

//The picture is there: it takes the place of the answer box, with what can be done with it
void showPictureFile(const std::wstring& path) {
    //a size was chosen: the picture is cut to exactly that many pixels (the AI draws at sizes of its own), and the cut picture is what is shown,
    //copied, inserted and saved. When it cannot be cut the picture of the AI is kept, and the window says so.
    const vpreset::ImageSize* size = g_requestedSize >= 0 && (size_t)g_requestedSize < g_presets.imageSizes.size()
                                         ? &g_presets.imageSizes[(size_t)g_requestedSize] : NULL;
    PictureFile::Picture picture;
    std::wstring fitted;
    if (size != NULL) {
        fitted = PictureFile::fitToSize(path, size->width, size->height);
        if (!fitted.empty() && !PictureFile::load(fitted, picture)) {
            PictureFile::deleteFitted(fitted);
            fitted.clear();
        }
    }
    if (fitted.empty() && !PictureFile::load(path, picture)) {
        vai::Config forText;
        forText.provider = chosenProvider();
        const wchar_t* name = PathFindFileNameW(path.c_str());
        showFailure(AIText::forError(vai::Error(vai::ErrorCode::BadPicture, wideStringToUtf8(name)), forText));
        return;
    }
    g_picture = picture;
    g_fittedPath = fitted;
    g_imageRequest = false;
    g_state = Done;
    ShowWindow(g_output, SW_HIDE);
    ShowWindow(g_pictureView, SW_SHOW);
    ShowWindow(g_savePicture, SW_SHOW);
    ShowWindow(g_revealPicture, SW_SHOW);
    layout();
    InvalidateRect(g_pictureView, NULL, TRUE);
    wchar_t shown[MAX_PATH] = {0};
    if (!PathCompactPathExW(shown, path.c_str(), 64, 0))
        wcsncpy_s(shown, MAX_PATH, path.c_str(), _TRUNCATE);
    std::wstring head = !fitted.empty() ? L"Xong · " + utf8ToWideString(vpreset::imageSizeLabel(*size)) + L". "
                                        : (size != NULL ? L"Xong. Không cắt được ảnh đúng kích thước nên giữ ảnh của AI. " : L"Xong. ");
    setStatus(head + L"Ctrl+Shift+Enter để chèn ảnh, Ctrl+Shift+C để sao chép và đóng, bấm vào ảnh để xem lớn. " +
              (!fitted.empty() ? L"Codex lưu ảnh gốc, chưa cắt, ở " : L"Codex lưu ảnh ở ") + std::wstring(shown));
    updateButtons();
}

//Downloads, with a name of its own, without asking
void savePicture() {
    if (!hasPicture())
        return;
    std::wstring saved = PictureFile::saveCopy(g_picture.path, PictureFile::downloadsFolder());
    if (saved.empty()) {
        setStatus(L"Không lưu được ảnh vào thư mục Downloads.");
        return;
    }
    setStatus(L"Đã lưu vào Downloads: " + std::wstring(PathFindFileNameW(saved.c_str())));
}

void continueEditingResult() {
    if (g_state == Generating || hasPicture() || g_result.empty())
        return;
    std::wstring text = toEdit(g_result);
    SetWindowTextW(g_input, text.c_str());
    g_activePreset = -1;
    updatePresetButtons();
    updateButtons();
    SetFocus(g_input);
    SendMessageW(g_input, EM_SETSEL, (WPARAM)text.size(), (LPARAM)text.size());
    setStatus(L"Đã đưa kết quả lên ô yêu cầu. Chọn kiểu chuyển đổi hoặc gõ yêu cầu tiếp theo.");
}

void restorePreviousResult() {
    if (g_state == Generating || g_previousResult.empty())
        return;
    std::wstring restored = g_previousResult;
    g_previousResult = g_result;
    forgetPicture();
    g_result = restored;
    setOutputText(toEdit(restored));
    SendMessageW(g_output, EM_EMPTYUNDOBUFFER, 0, 0);
    g_state = Done;
    setStatus(L"Đã khôi phục bản trước.");
    updateButtons();
}

void stop() {
    if (g_state != Generating)
        return;
    g_imageRequest = false;
    stopRequest();
    g_state = g_result.empty() ? Idle : Done;
    setStatus(g_result.empty() ? L"Đã dừng." : L"Đã dừng. Phần đã viết được giữ lại.");
    updateButtons();
}

//A click on a conversion: chooses it and asks at once. Nothing happens while an answer is on its way.
void applyPreset(int index) {
    if (g_state == Generating || index < 0 || (size_t)index >= g_buttonPresets.size())
        return;
    if (!hasText()) {
        setHint(L"Hãy nhập hoặc dán đoạn văn cần chuyển đổi trước.");
        SetFocus(g_input);
        return;
    }
    g_activePreset = index;
    if ((size_t)index < g_presetGroups.size())
        selectGroup(g_presetGroups[(size_t)index]);           //the button that is down must be in view
    updatePresetButtons();
    SetFocus(g_input);          //the button that was clicked is about to be turned off while the answer comes, and Esc must still stop it
    ask();
}

std::wstring g_pasteText;
HWND g_pasteTarget = NULL;

//the keys of the shortcut (Ctrl+Shift+Enter) may still be down: Ctrl+V sent now would be Ctrl+Shift+V
void pasteResult() {
    TextInserter::insertText(g_pasteText, g_pasteTarget);
    g_pasteText.clear();
}

std::vector<BYTE> g_pasteDib, g_pastePng;

//the keys of the shortcut may still be down, as for a text
void pastePicture() {
    TextInserter::insertPicture(g_pasteDib, g_pastePng, g_pasteTarget);
    g_pasteDib.clear();
    g_pastePng.clear();
}

void insertResult() {
    if (g_state == Generating)
        return;
    if (hasPicture()) {
        g_pasteDib = g_picture.dib;
        g_pastePng = g_picture.png;
        g_pasteTarget = g_target;
        AIAssistant::hide(); //the picture of the window is gone, the copy above is what is pasted
        TextInserter::runWhenKeysReleased(pastePicture);
        return;
    }
    if (g_result.empty())
        return;
    g_pasteText = g_result;
    g_pasteTarget = g_target;
    AIAssistant::hide(); //the text of the window is gone, the copy above is what is pasted
    TextInserter::runWhenKeysReleased(pasteResult);
}

//Puts the answer on the clipboard and closes the window, as the same action on macOS. The window closes only after the clipboard
//took the text: when it did not (another program holds the clipboard) the answer stays for another try.
void copyAndClose() {
    if (g_state == Generating)
        return;
    if (hasPicture()) {
        if (PictureFile::copyToClipboard(g_window, g_picture))
            AIAssistant::hide();
        else
            setStatus(L"Không sao chép được: chương trình khác đang giữ clipboard. Hãy thử lại.");
        return;
    }
    if (g_result.empty())
        return;
    bool copied = false;
    if (OpenClipboard(g_window)) {
        EmptyClipboard();
        size_t bytes = (g_result.size() + 1) * sizeof(wchar_t);
        HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, bytes);
        if (memory) {
            void* destination = GlobalLock(memory);
            if (destination) {
                memcpy(destination, g_result.c_str(), bytes);
                GlobalUnlock(memory);
                copied = SetClipboardData(CF_UNICODETEXT, memory) != NULL;
            }
            if (!copied)
                GlobalFree(memory); //the clipboard owns the memory only when it was taken
        }
        CloseClipboard();
    }
    if (copied)
        AIAssistant::hide();
    else
        setStatus(L"Không sao chép được: chương trình khác đang giữ clipboard. Hãy thử lại.");
}

//The ready-made conversions: a row with the caption and the tabs, and under it the buttons of the selected tab, in rows that break where the width
//of the window ends (a row of controls does not wrap by itself). Without groups in the file there are no tabs and the buttons follow the caption.
//"Tuỳ chỉnh..." follows the tabs; when they do not all fit in one row the caption goes, as the tabs say what they are.
//With `move` false it only measures. Returns the height the rows need.
int layoutPresets(int x, int y, int width, bool move) {
    if (g_presetButtons.empty())
        return 0;
    int gap = px(6), rowHeight = px(26);
    bool tabs = !g_groupButtons.empty();
    int need = g_presetCaptionWidth + gap + g_customizeWidth;
    for (size_t i = 0; i < g_groupWidths.size(); i++)
        need += g_groupWidths[i] + gap;
    bool caption = !tabs || need <= width;
    if (move) {
        MoveWindow(g_presetCaption, x, y + px(4), g_presetCaptionWidth, px(20), TRUE);
        ShowWindow(g_presetCaption, caption ? SW_SHOW : SW_HIDE);
    }
    int rowY = y, cx = caption ? x + g_presetCaptionWidth + gap : x;
    if (tabs) {
        for (size_t i = 0; i <= g_groupButtons.size(); i++) {
            bool last = i == g_groupButtons.size();
            int w = last ? g_customizeWidth : g_groupWidths[i];
            if (cx > x && cx + w > x + width) {
                rowY += rowHeight + px(4);
                cx = x;
            }
            if (move)
                MoveWindow(last ? g_customize : g_groupButtons[i], cx, rowY, w, rowHeight, TRUE);
            cx += w + gap;
        }
        rowY += rowHeight + px(4);
        cx = x;
    }
    int rowStart = cx;
    for (size_t i = 0; i < g_presetButtons.size(); i++) {
        if (tabs && g_presetGroups[i] != g_activeGroup)
            continue;                                   //of another tab: hidden, and it takes no room
        int w = g_presetWidths[i];
        if (cx > rowStart && cx + w > x + width) {      //it does not fit: the next row, from the left edge
            rowY += rowHeight + px(4);
            cx = rowStart = x;
        }
        if (move)
            MoveWindow(g_presetButtons[i], cx, rowY, w, rowHeight, TRUE);
        cx += w + gap;
    }
    return rowY + rowHeight - y;
}

void layout() {
    RECT client;
    GetClientRect(g_window, &client);
    int width = client.right, height = client.bottom;
    int pad = px(14), gap = px(8);
    int y = pad;
    int rowHeight = px(28);

    int settingsWidth = px(104);
    bool isAgent = vai::agent::find(chosenProvider().id) != NULL;
    if (isAgent && g_agentModel && g_effort) {
        int providerWidth = px(140);
        int effortWidth = px(130);
        int modelWidth = (std::max)(px(120), width - pad * 2 - providerWidth - effortWidth - settingsWidth - gap * 3);
        MoveWindow(g_provider, pad, y, providerWidth, px(300), TRUE);
        MoveWindow(g_agentModel, pad + providerWidth + gap, y, modelWidth, px(300), TRUE);
        MoveWindow(g_effort, pad + providerWidth + gap + modelWidth + gap, y, effortWidth, px(300), TRUE);
        MoveWindow(g_settings, width - pad - settingsWidth, y, settingsWidth, rowHeight, TRUE);
    } else {
        int comboWidth = px(220);
        MoveWindow(g_provider, pad, y, comboWidth, px(300), TRUE);
        MoveWindow(g_settings, width - pad - settingsWidth, y, settingsWidth, rowHeight, TRUE);
        MoveWindow(g_model, pad + comboWidth + gap, y + px(5), width - pad * 2 - comboWidth - settingsWidth - gap * 2, px(20), TRUE);
    }
    y += rowHeight + gap;

    MoveWindow(g_context, pad, y, width - pad * 2, px(38), TRUE);
    y += px(38) + gap;

    MoveWindow(g_labelInput, pad, y, width - pad * 2, px(20), TRUE);
    y += px(20);
    int stripHeight = layoutPresets(pad, 0, width - pad * 2, false);
    int inputHeight = (std::max)(px(90), (height - y - px(226) - (stripHeight > 0 ? stripHeight + gap : 0)) / 2);
    MoveWindow(g_input, pad, y, width - pad * 2, inputHeight, TRUE);
    y += inputHeight + gap;
    if (stripHeight > 0) {
        layoutPresets(pad, y, width - pad * 2, true);
        y += stripHeight + gap;
    }

    //the picture: its size on the left, the button that makes it on the right
    int askWidth = px(150), imageWidth = px(190), captionWidth = px(112);
    MoveWindow(g_sizeCaption, pad, y + px(6), captionWidth, px(20), TRUE);
    MoveWindow(g_sizeCombo, pad + captionWidth, y + px(2), (std::max)(px(200), width - pad * 2 - captionWidth - imageWidth - gap), px(300), TRUE);
    MoveWindow(g_image, width - pad - imageWidth, y, imageWidth, rowHeight + px(4), TRUE);
    y += rowHeight + px(4) + gap;

    MoveWindow(g_ask, pad, y, askWidth, rowHeight + px(4), TRUE);
    int statusLeft = pad + askWidth + gap;
    if (g_faster && IsWindowVisible(g_faster)) {
        int fasterWidth = px(148);
        MoveWindow(g_status, statusLeft, y + px(4), (std::max)(px(80), width - pad - statusLeft - fasterWidth - gap), px(36), TRUE);
        MoveWindow(g_faster, width - pad - fasterWidth, y, fasterWidth, rowHeight + px(4), TRUE);
    } else {
        MoveWindow(g_status, statusLeft, y + px(4), width - pad - statusLeft, px(36), TRUE);
    }
    y += rowHeight + px(4) + gap;

    //the label of the answer, and on its line what can be done with a picture or text
    int saveWidth = px(150), revealWidth = px(120);
    int prevWidth = px(96), continueWidth = px(108);
    MoveWindow(g_labelOutput, pad, y, width - pad * 2 - saveWidth - revealWidth - gap * 2, px(24), TRUE);
    MoveWindow(g_savePicture, width - pad - saveWidth - revealWidth - gap, y - px(2), saveWidth, px(26), TRUE);
    MoveWindow(g_revealPicture, width - pad - revealWidth, y - px(2), revealWidth, px(26), TRUE);
    MoveWindow(g_prevResult, width - pad - prevWidth - continueWidth - gap, y - px(2), prevWidth, px(26), TRUE);
    MoveWindow(g_continue, width - pad - continueWidth, y - px(2), continueWidth, px(26), TRUE);
    y += px(26);
    int bottom = height - pad - rowHeight - gap;
    MoveWindow(g_output, pad, y, width - pad * 2, (std::max)(px(60), bottom - y), TRUE);
    MoveWindow(g_pictureView, pad, y, width - pad * 2, (std::max)(px(60), bottom - y), TRUE);
    int buttonsTop = height - pad - rowHeight;
    MoveWindow(g_insert, pad, buttonsTop, px(290), rowHeight, TRUE);
    MoveWindow(g_copy, pad + px(290) + gap, buttonsTop, px(250), rowHeight, TRUE);
}

HWND child(const wchar_t* cls, const wchar_t* text, DWORD style, int id, DWORD exStyle = 0) {
    HWND control = CreateWindowExW(exStyle, cls, text, WS_CHILD | WS_VISIBLE | style, 0, 0, 10, 10, g_window, (HMENU)(INT_PTR)id,
                                   GetModuleHandleW(NULL), NULL);
    SendMessageW(control, WM_SETFONT, (WPARAM)g_font, TRUE);
    return control;
}

//the keys of the assistant, read in both text boxes (the answer box is read only but can have the keyboard)
LRESULT CALLBACK editProc(HWND edit, UINT message, WPARAM wParam, LPARAM lParam) {
    WNDPROC original = (WNDPROC)GetWindowLongPtrW(edit, GWLP_USERDATA);
    //with Ctrl held, Enter is ours: the dialog manager would press the default button ("Tạo") instead. Without Ctrl, Tab and Esc
    //keep moving and closing as in any dialog.
    if (message == WM_GETDLGCODE && GetKeyState(VK_CONTROL) < 0)
        return DLGC_WANTALLKEYS | (LRESULT)CallWindowProcW(original, edit, message, wParam, lParam);
    //Ctrl+Alt+Enter asks for a picture: Alt makes it a "system" key message
    if (message == WM_SYSKEYDOWN && wParam == VK_RETURN && GetKeyState(VK_CONTROL) < 0 && GetKeyState(VK_SHIFT) >= 0 && edit == g_input) {
        askForImage();
        return 0;
    }
    if (message == WM_SYSCHAR && wParam == '\r' && GetKeyState(VK_CONTROL) < 0)
        return 0; //the character of that Enter is not for the box (and no beep)
    if (message == WM_KEYDOWN) {
        bool control = GetKeyState(VK_CONTROL) < 0, shift = GetKeyState(VK_SHIFT) < 0;
        if (wParam == VK_RETURN && control && !shift && GetKeyState(VK_MENU) >= 0 && edit == g_input) {
            ask();
            return 0;
        }
        if (wParam == VK_RETURN && control && shift) {
            insertResult();
            return 0;
        }
        if (wParam == 'C' && control && shift) {
            copyAndClose();
            return 0;
        }
    }
    if (message == WM_CHAR && wParam == '\n' && GetKeyState(VK_CONTROL) < 0)
        return 0; //Ctrl+Enter is not a character of the request
    return CallWindowProcW(original, edit, message, wParam, lParam);
}

//Shows the buttons of one tab of the conversions and hides the others, then lays the window out again
void selectGroup(int index) {
    if (g_groupButtons.empty() || index < 0 || (size_t)index >= g_groupButtons.size())
        return;
    g_activeGroup = index;
    for (size_t i = 0; i < g_groupButtons.size(); i++)
        SendMessageW(g_groupButtons[i], BM_SETCHECK, (int)i == index ? BST_CHECKED : BST_UNCHECKED, 0);
    for (size_t i = 0; i < g_presetButtons.size(); i++)
        ShowWindow(g_presetButtons[i], g_presetGroups[i] == index ? SW_SHOW : SW_HIDE);
    layout();
    InvalidateRect(g_window, NULL, TRUE);
}

void buildPresets();

//The user pinned, wrote, changed or deleted something: the tabs and the buttons are made again, on the tab that was open
void rebuildPresets() {
    std::string open = (size_t)g_activeGroup < g_groups.size() ? g_groups[(size_t)g_activeGroup].id : std::string();
    std::string active = g_activePreset >= 0 ? g_buttonPresets[(size_t)g_activePreset].id : std::string();
    HWND focus = GetFocus();
    bool lost = focus != NULL && (focus == g_customize || std::find(g_presetButtons.begin(), g_presetButtons.end(), focus) != g_presetButtons.end() ||
                                  std::find(g_groupButtons.begin(), g_groupButtons.end(), focus) != g_groupButtons.end());
    buildPresets();
    //what "Tạo lại" asks again is the conversion as it is now; one that was deleted applies no more
    for (size_t i = 0; i < g_buttonPresets.size() && g_activePreset < 0; i++)
        if (g_buttonPresets[i].id == active)
            g_activePreset = (int)i;
    int group = 0;
    for (size_t i = 0; i < g_groups.size(); i++)
        if (g_groups[i].id == open)
            group = (int)i;
    selectGroup(group);
    updatePresetButtons();
    if (lost)
        SetFocus(g_input);
}

void togglePin(size_t index) {
    if (index >= g_buttonPresets.size())
        return;
    std::string id = g_buttonPresets[index].id;
    std::wstring title = utf8ToWideString(g_buttonPresets[index].title);
    vpreset::UserPresets& user = AIPresetManager::presets(g_presets);
    bool wasPinned = user.isPinned(id);
    if (!(wasPinned ? user.unpin(id) : user.pin(id)))
        return;
    bool saved = AIPresetManager::save();
    rebuildPresets();
    if (g_state != Generating)                       //the line is for the progress then
        setStatus(!saved ? std::wstring(L"Không ghi được file ghim vào thư mục dữ liệu của VOpenKey AI.")
                         : (wasPinned ? L"Đã bỏ ghim \"" + title + L"\"." : L"Đã ghim \"" + title + L"\" vào thẻ Yêu thích."));
}

//The right button of the mouse (or the menu key) on a conversion: pin it in "Yêu thích", or take it out. A button that is off, as they all are while
//the box is empty, gets no message of the mouse: it goes to this window, which looks for the button itself.
bool showPresetMenu(HWND from, LPARAM where) {
    POINT at = {(short)LOWORD(where), (short)HIWORD(where)};
    if (from == g_window && where != -1) {
        POINT inside = at;
        ScreenToClient(g_window, &inside);
        from = ChildWindowFromPointEx(g_window, inside, CWP_SKIPINVISIBLE);
    }
    std::vector<HWND>::iterator found = std::find(g_presetButtons.begin(), g_presetButtons.end(), from);
    if (from == NULL || found == g_presetButtons.end())
        return false;
    size_t index = (size_t)(found - g_presetButtons.begin());
    if (where == -1) {                               //from the keyboard
        RECT rect;
        GetWindowRect(from, &rect);
        at.x = rect.left;
        at.y = rect.bottom;
    }
    const vpreset::UserPresets& user = AIPresetManager::presets(g_presets);
    bool pinned = user.isPinned(g_buttonPresets[index].id), possible = pinned || user.canPinMore();
    HMENU menu = CreatePopupMenu();
    if (!menu)
        return true;
    AppendMenuW(menu, MF_STRING | (possible ? MF_ENABLED : MF_GRAYED), 1,
                pinned ? L"Bỏ ghim" : (possible ? L"Ghim vào Yêu thích" : L"Ghim vào Yêu thích (đã đủ 10 kiểu)"));
    int chosen = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_NONOTIFY | TPM_RIGHTBUTTON, at.x, at.y, 0, g_window, NULL);
    DestroyMenu(menu);
    if (chosen == 1)
        PostMessageW(g_window, kMessageTogglePin, (WPARAM)index, 0);
    return true;
}

//A row of the menu of sizes was chosen: "Tự chọn" and the sizes are choices, the title of a group is not (the choice goes back)
void chooseSize() {
    int row = (int)SendMessageW(g_sizeCombo, CB_GETCURSEL, 0, 0);
    if (row < 0 || (size_t)row >= g_sizeRows.size())
        return;
    if (g_sizeRows[(size_t)row] == -2) {
        int back = 0;
        for (size_t i = 0; i < g_sizeRows.size(); i++)
            if (g_sizeRows[i] == g_chosenSize)
                back = (int)i;
        SendMessageW(g_sizeCombo, CB_SETCURSEL, (WPARAM)back, 0);
        return;
    }
    g_chosenSize = g_sizeRows[(size_t)row];
}

//The picture that Codex made, in the place of the answer box: as large as fits, a click opens it in the program of the user for it
LRESULT CALLBACK pictureProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(window, &ps);
        RECT client;
        GetClientRect(window, &client);
        PictureFile::draw(dc, client, g_picture, FeatureTheme::colors().field);
        EndPaint(window, &ps);
        return 0;
    }
    case WM_ERASEBKGND:
        return 1;
    case WM_SETCURSOR:
        SetCursor(LoadCursor(NULL, hasPicture() ? IDC_HAND : IDC_ARROW));
        return TRUE;
    case WM_LBUTTONUP:
        if (hasPicture())
            PictureFile::openWithDefaultProgram(g_picture.path);
        return 0;
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

LRESULT CALLBACK windowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_SIZE:
        if (g_ask)
            layout();
        return 0;
    case WM_GETMINMAXINFO: {
        MINMAXINFO* info = (MINMAXINFO*)lParam;
        info->ptMinTrackSize.x = px(600);      //wide enough for the conversions of a tab to fit in two rows
        info->ptMinTrackSize.y = px(640);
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
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLORBTN: {
        FeatureTheme::Colors theme = FeatureTheme::colors();
        int id = GetDlgCtrlID((HWND)lParam);
        bool quiet = id == kIdContext || id == kIdModel || id == kIdStatus;
        bool error = id == kIdStatus && g_state == Failed;
        SetTextColor((HDC)wParam, error ? theme.errorText : (quiet ? theme.secondaryText : theme.text));
        SetBkColor((HDC)wParam, theme.background);
        return (LRESULT)g_backgroundBrush;
    }
    case WM_COMMAND: {
        int id = LOWORD(wParam);
        if (id == kIdAsk) {
            if (g_state == Generating) stop(); else ask();
        } else if (id == kIdImage) {
            askForImage();
        } else if (id == kIdSavePicture) {
            savePicture();
        } else if (id == kIdRevealPicture) {
            PictureFile::showInExplorer(g_picture.path);
        } else if (id == kIdContinue) {
            continueEditingResult();
        } else if (id == kIdPrevResult) {
            restorePreviousResult();
        } else if (id == kIdFaster) {
            askAgainFaster();
        } else if (id == kIdInsert) {
            insertResult();
        } else if (id == kIdCopy) {
            copyAndClose();
        } else if (id >= kIdPresetFirst && id < kIdPresetFirst + (int)g_presetButtons.size() && HIWORD(wParam) == BN_CLICKED) {
            applyPreset(id - kIdPresetFirst);
        } else if (id >= kIdGroupFirst && id < kIdGroupFirst + (int)g_groupButtons.size() && HIWORD(wParam) == BN_CLICKED) {
            selectGroup(id - kIdGroupFirst);
        } else if (id == kIdCustomize) {
            AIPresetManager::show(window, g_presets, rebuildPresets);
        } else if (id == kIdSize && HIWORD(wParam) == CBN_SELCHANGE) {
            chooseSize();
        } else if (id == kIdInput && HIWORD(wParam) == EN_CHANGE) {
            //the text is no longer the one the conversion was chosen for: what is typed now is a request of its own
            g_activePreset = -1;
            updatePresetButtons();
            if (g_hintShown && g_state == Idle)
                setStatus(L"");
        } else if (id == kIdOutput && HIWORD(wParam) == EN_CHANGE && !g_updatingOutput) {
            if (g_state == Done && !hasPicture()) {
                g_result = fromEdit(textOf(g_output));
                updateButtons();
            }
        } else if (id == kIdSettings) {
            AISettingsDialog::show();
        } else if (id == kIdProvider && HIWORD(wParam) == CBN_SELCHANGE) {
            AISettings::setProviderId(chosenProvider().id);
            showModel();
            setStatus(L"");
            updateButtons(); //only Codex makes pictures
        } else if (id == kIdAgentModel && HIWORD(wParam) == CBN_SELCHANGE && !g_fillingAgent) {
            int row = (int)SendMessageW(g_agentModel, CB_GETCURSEL, 0, 0);
            if (row >= 0 && (size_t)row < g_agentModelValues.size()) {
                AISettings::setModel(chosenProvider(), g_agentModelValues[(size_t)row]);
                showModel();
            }
        } else if (id == kIdEffort && HIWORD(wParam) == CBN_SELCHANGE && !g_fillingAgent) {
            int row = (int)SendMessageW(g_effort, CB_GETCURSEL, 0, 0);
            if (row >= 0 && (size_t)row < g_effortValues.size())
                AISettings::setEffort(chosenProvider(), g_effortValues[(size_t)row]);
        } else if (id == IDCANCEL) { //Esc: stops what is going on, otherwise closes
            if (g_state == Generating) stop(); else AIAssistant::hide();
        }
        return 0;
    }
    case WM_CONTEXTMENU:
        if (showPresetMenu((HWND)wParam, lParam))
            return 0;
        break;
    case kMessageTogglePin:
        togglePin((size_t)wParam);
        return 0;
    case WM_TIMER:
        if (wParam == kTimerSeconds) {
            tickSeconds();
        }
        return 0;
    case AIClient::kMessageText: {
        std::wstring* piece = (std::wstring*)lParam;
        if (piece) {
            if ((unsigned)wParam == g_request && g_state == Generating) {
                g_result += *piece;
                appendOutput(*piece);
            }
            delete piece;
        }
        return 0;
    }
    case AIClient::kMessageImage: {
        AIClient::ImageDone* done = (AIClient::ImageDone*)lParam;
        if (done) {
            if ((unsigned)wParam == g_request && g_state == Generating) {
                g_request = 0;
                g_imageRequest = false;
                KillTimer(window, kTimerSeconds);
                if (done->error.ok())
                    showPictureFile(done->path);
                else
                    showFailure(done->message);
            }
            delete done;
        }
        return 0;
    }
    case AIClient::kMessageModels: {
        AIClient::Models* loaded = (AIClient::Models*)lParam;
        if (loaded) {
            if ((unsigned)wParam == g_modelsRequest) {
                g_modelsRequest = 0;
                if (loaded->error.ok() && !loaded->names.empty())
                    showModel();
            }
            delete loaded;
        }
        return 0;
    }
    case AIClient::kMessageDone: {
        AIClient::Done* done = (AIClient::Done*)lParam;
        if (done) {
            if ((unsigned)wParam == g_request && g_state == Generating) {
                g_request = 0;
                g_slowLevelName.clear();
                if (g_faster && IsWindowVisible(g_faster)) {
                    ShowWindow(g_faster, SW_HIDE);
                    layout();
                }
                KillTimer(window, kTimerSeconds);
                if (done->error.ok()) {
                    g_state = Done;
                    //the rhymes and the number of syllables of a poem are the AI's word: the window does not count them
                    setStatus(g_poemRequest ? L"Xong. Số tiếng và vần của thơ chưa được kiểm tra, hãy đọc lại. Ctrl+Shift+Enter để chèn, Ctrl+Shift+C để sao chép và đóng."
                                            : L"Xong. Ctrl+Shift+Enter để chèn vào chỗ đang gõ, Ctrl+Shift+C để sao chép và đóng.");
                    updateButtons();
                } else {
                    //what came before the error stays readable
                    showFailure(done->message);
                }
            }
            delete done;
        }
        return 0;
    }
    case WM_SETTINGCHANGE:
    case WM_THEMECHANGED:
        if (FeatureTheme::isThemeChangeMessage(message, lParam)) {
            FeatureTheme::Colors theme = FeatureTheme::colors();
            if (g_fieldBrush) DeleteObject(g_fieldBrush);
            if (g_backgroundBrush) DeleteObject(g_backgroundBrush);
            g_fieldBrush = CreateSolidBrush(theme.field);
            g_backgroundBrush = CreateSolidBrush(theme.background);
            FeatureTheme::applyWindowTheme(window);
            RedrawWindow(window, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_FRAME);
        }
        return 0;
    case WM_CLOSE:
        AIAssistant::hide();
        return 0;
    case WM_DESTROY:
        FeatureWindows::unregisterDialog(window);
        g_window = NULL;
        g_presetButtons.clear();
        g_presetWidths.clear();
        g_presetTips.clear();
        g_presetCaption = g_customize = g_presetTip = NULL;
        g_buttonPresets.clear();
        g_groups.clear();
        g_groupButtons.clear();
        g_groupWidths.clear();
        g_presetGroups.clear();
        g_activeGroup = 0;
        g_activePreset = -1;
        g_sizeCaption = g_sizeCombo = NULL;
        g_sizeRows.clear();
        g_chosenSize = g_requestedSize = -1;
        PictureFile::deleteFitted(g_fittedPath);
        g_fittedPath.clear();
        return 0;
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

//A button (a tab, a conversion): push-like check boxes, as a radio group breaks when the control that ends it is hidden; the state is set by hand.
//A title of the user can be long: it is cut, and the tip has it whole. Its "&" is a letter, not the mark of a shortcut key.
HWND presetButton(HDC dc, const std::string& title, int id, bool ofUser, int& width) {
    std::wstring text = utf8ToWideString(title);
    const int widest = px(220);
    SIZE size = {0, 0};
    GetTextExtentPoint32W(dc, text.c_str(), (int)text.size(), &size);
    if (ofUser && size.cx + px(24) > widest) {
        while (!text.empty() && size.cx + px(24) > widest) {
            text.resize(text.size() - 1);
            std::wstring cut = text + L"\x2026";
            GetTextExtentPoint32W(dc, cut.c_str(), (int)cut.size(), &size);
        }
        text += L"\x2026";
    }
    if (ofUser)
        for (size_t at = text.find(L'&'); at != std::wstring::npos; at = text.find(L'&', at + 2))
            text.insert(at, 1, L'&');
    width = size.cx + px(24);
    return child(L"BUTTON", text.c_str(), WS_TABSTOP | BS_CHECKBOX | BS_PUSHLIKE, id);
}

//The row of ready-made conversions, from the file of the program, and what the user pinned or wrote; without a usable file there is no row and the
//window is what it was. Called again when the user changes something: what was there is removed first.
void buildPresets() {
    for (size_t i = 0; i < g_presetButtons.size(); i++)
        DestroyWindow(g_presetButtons[i]);
    for (size_t i = 0; i < g_groupButtons.size(); i++)
        DestroyWindow(g_groupButtons[i]);
    if (g_presetTip) DestroyWindow(g_presetTip);
    if (g_presetCaption) DestroyWindow(g_presetCaption);
    if (g_customize) DestroyWindow(g_customize);
    g_customize = g_presetTip = NULL;
    g_buttonPresets.clear();
    g_groups.clear();
    g_presetButtons.clear();
    g_presetWidths.clear();
    g_presetTips.clear();
    g_presetCaption = NULL;
    g_groupButtons.clear();
    g_groupWidths.clear();
    g_presetGroups.clear();
    g_activeGroup = 0;
    g_activePreset = -1;
    if (!vpreset::parse(FeatureStorage::resourceText(IDR_AI_PRESETS), g_presets) || g_presets.list.empty())
        return;
    g_presetCaption = child(L"STATIC", L"Chuyển đổi nhanh:", SS_NOPREFIX, kIdPresetCaption);
    HDC dc = GetDC(g_window);
    HGDIOBJ old = SelectObject(dc, g_font);
    SIZE size = {0, 0};
    GetTextExtentPoint32W(dc, L"Chuyển đổi nhanh:", 17, &size);
    g_presetCaptionWidth = size.cx + px(6);
    g_buttonPresets = g_presets.list;
    g_groups = g_presets.groups;
    if (!g_groups.empty()) {
        const vpreset::UserPresets& user = AIPresetManager::presets(g_presets);
        std::vector<std::string> favorites = user.favorites();
        for (size_t i = 0; i < favorites.size(); i++) {
            const vpreset::UserPreset* own = user.find(favorites[i]);
            const vpreset::Preset* ready = vpreset::find(g_presets, favorites[i]);
            vpreset::Preset preset = ready != NULL ? *ready : vpreset::Preset();
            if (own != NULL) {
                if (!own->usable())
                    continue;                           //still being written
                preset.id = own->id;
                preset.title = own->title;
                preset.summary = own->summary;
                preset.instruction = own->instruction;
                preset.poem = false;
            }
            preset.group = kFavoriteGroup;
            g_buttonPresets.push_back(preset);
        }
        if (g_buttonPresets.size() > g_presets.list.size()) {
            vpreset::Group favorite;
            favorite.id = kFavoriteGroup;
            favorite.title = wideStringToUtf8(L"Yêu thích");
            g_groups.insert(g_groups.begin(), favorite);
        }
        g_customize = child(L"BUTTON", L"Tuỳ chỉnh...", WS_TABSTOP | BS_PUSHBUTTON, kIdCustomize);
        GetTextExtentPoint32W(dc, L"Tuỳ chỉnh...", 12, &size);
        g_customizeWidth = size.cx + px(24);
    }
    for (size_t i = 0; i < g_groups.size() && i < 8; i++) {
        int width = 0;
        HWND tab = presetButton(dc, g_groups[i].title, kIdGroupFirst + (int)i, false, width);
        g_groupButtons.push_back(tab);
        g_groupWidths.push_back(width);
        SendMessageW(tab, BM_SETCHECK, i == 0 ? BST_CHECKED : BST_UNCHECKED, 0);
    }
    for (size_t i = 0; i < g_buttonPresets.size(); i++) {
        const vpreset::Preset& preset = g_buttonPresets[i];
        int width = 0;
        HWND button = presetButton(dc, preset.title, kIdPresetFirst + (int)i, i >= g_presets.list.size(), width);
        g_presetButtons.push_back(button);
        g_presetWidths.push_back(width);
        std::string tip = preset.summary;
        if (i >= g_presets.list.size())
            tip = preset.summary.empty() ? preset.title : preset.title + "\n" + preset.summary;
        g_presetTips.push_back(utf8ToWideString(tip));
        int group = -1;
        for (size_t g = 0; g < g_groups.size() && g < g_groupButtons.size(); g++)
            if (g_groups[g].id == preset.group)
                group = (int)g;
        if (group < 0 && !g_groupButtons.empty())
            group = 0;                                  //a preset of a group that has no tab is in the first
        g_presetGroups.push_back(group);
        if (!g_groupButtons.empty() && group != g_activeGroup)
            ShowWindow(button, SW_HIDE);                //only the first tab is shown at first
    }
    //Tab goes through them after the box, also when they are made again after the controls that follow
    std::vector<HWND> order(1, g_presetCaption);
    order.insert(order.end(), g_groupButtons.begin(), g_groupButtons.end());
    if (g_customize)
        order.push_back(g_customize);
    order.insert(order.end(), g_presetButtons.begin(), g_presetButtons.end());
    HWND before = g_input;
    for (size_t i = 0; i < order.size(); i++) {
        SetWindowPos(order[i], before, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        before = order[i];
    }
    SelectObject(dc, old);
    ReleaseDC(g_window, dc);
    //what each does, as a tip (the list of the tips is complete before the first is given out: it must not move)
    HWND tip = CreateWindowExW(0, TOOLTIPS_CLASSW, NULL, WS_POPUP | TTS_ALWAYSTIP, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT,
                               g_window, NULL, GetModuleHandleW(NULL), NULL);
    g_presetTip = tip;
    if (!tip)
        return;
    SendMessageW(tip, TTM_SETMAXTIPWIDTH, 0, px(320));
    for (size_t i = 0; i < g_presetButtons.size(); i++) {
        TOOLINFOW info = {0};
        info.cbSize = sizeof(info);
        info.hwnd = g_window;
        info.uFlags = TTF_IDISHWND | TTF_SUBCLASS;
        info.uId = (UINT_PTR)g_presetButtons[i];
        info.lpszText = const_cast<wchar_t*>(g_presetTips[i].c_str());
        SendMessageW(tip, TTM_ADDTOOLW, 0, (LPARAM)&info);
    }
}

//The menu of the sizes of the picture: "Tự chọn" first, then the sizes under the title of their group (the file orders them by group)
void buildSizeMenu() {
    g_sizeRows.clear();
    g_chosenSize = g_requestedSize = -1;
    SendMessageW(g_sizeCombo, CB_RESETCONTENT, 0, 0);
    SendMessageW(g_sizeCombo, CB_ADDSTRING, 0, (LPARAM)L"Tự chọn");
    g_sizeRows.push_back(-1);
    for (size_t g = 0; g < g_presets.imageGroups.size(); g++) {
        bool titled = false;
        for (size_t i = 0; i < g_presets.imageSizes.size(); i++) {
            if (g_presets.imageSizes[i].group != g_presets.imageGroups[g].id)
                continue;
            if (!titled) {
                std::wstring title = L"— " + utf8ToWideString(g_presets.imageGroups[g].title) + L" —";
                SendMessageW(g_sizeCombo, CB_ADDSTRING, 0, (LPARAM)title.c_str());
                g_sizeRows.push_back(-2);
                titled = true;
            }
            std::wstring label = utf8ToWideString(vpreset::imageSizeLabel(g_presets.imageSizes[i]));
            SendMessageW(g_sizeCombo, CB_ADDSTRING, 0, (LPARAM)label.c_str());
            g_sizeRows.push_back((int)i);
        }
    }
    SendMessageW(g_sizeCombo, CB_SETCURSEL, 0, 0);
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
    WNDCLASSEXW pictureClass = {sizeof(pictureClass)};
    pictureClass.lpfnWndProc = pictureProc;
    pictureClass.hInstance = instance;
    pictureClass.lpszClassName = kPictureClassName;
    pictureClass.hCursor = LoadCursor(NULL, IDC_ARROW);
    if (!RegisterClassExW(&pictureClass) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
        return false;
    g_dpi = FeatureTheme::dpi();
    if (g_font) DeleteObject(g_font);
    if (g_boldFont) DeleteObject(g_boldFont);
    if (g_fieldBrush) DeleteObject(g_fieldBrush);
    if (g_backgroundBrush) DeleteObject(g_backgroundBrush);
    FeatureTheme::Colors theme = FeatureTheme::colors();
    g_font = FeatureTheme::font(10, g_dpi);
    g_boldFont = FeatureTheme::font(10, g_dpi, true);
    g_fieldBrush = CreateSolidBrush(theme.field);
    g_backgroundBrush = CreateSolidBrush(theme.background);

    g_window = CreateWindowExW(WS_EX_TOPMOST, kClassName, L"Trợ lý AI - VOpenKey AI", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                               CW_USEDEFAULT, CW_USEDEFAULT, px(700), px(700), NULL, NULL, instance, NULL);
    if (!g_window)
        return false;
    FeatureTheme::applyWindowTheme(g_window);
    FeatureWindows::registerDialog(g_window);
    g_provider = child(L"COMBOBOX", L"", WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST, kIdProvider);
    g_model = child(L"STATIC", L"", SS_ENDELLIPSIS, kIdModel);
    g_agentModel = child(L"COMBOBOX", L"", WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST, kIdAgentModel);
    g_effort = child(L"COMBOBOX", L"", WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST, kIdEffort);
    ShowWindow(g_agentModel, SW_HIDE);
    ShowWindow(g_effort, SW_HIDE);
    g_settings = child(L"BUTTON", L"Cài đặt AI...", WS_TABSTOP | BS_PUSHBUTTON, kIdSettings);
    g_context = child(L"STATIC", L"", 0, kIdContext);
    g_labelInput = child(L"STATIC", L"Yêu cầu của bạn", 0, kIdLabelInput);
    SendMessageW(g_labelInput, WM_SETFONT, (WPARAM)g_boldFont, TRUE);
    g_input = child(L"EDIT", L"", WS_TABSTOP | WS_VSCROLL | ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN, kIdInput, WS_EX_CLIENTEDGE);
    SendMessageW(g_input, EM_SETLIMITTEXT, 200000, 0);
    SetWindowLongPtrW(g_input, GWLP_USERDATA, SetWindowLongPtrW(g_input, GWLP_WNDPROC, (LONG_PTR)editProc));
    buildPresets();
    g_sizeCaption = child(L"STATIC", L"Kích thước ảnh:", SS_NOPREFIX, kIdSizeCaption);
    g_sizeCombo = child(L"COMBOBOX", L"", WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST, kIdSize);
    buildSizeMenu();
    g_image = child(L"BUTTON", L"Tạo ảnh (Ctrl+Alt+Enter)", WS_TABSTOP | BS_PUSHBUTTON, kIdImage);
    g_ask = child(L"BUTTON", L"Tạo (Ctrl+Enter)", WS_TABSTOP | BS_DEFPUSHBUTTON, kIdAsk);
    g_status = child(L"STATIC", L"", 0, kIdStatus);
    g_faster = child(L"BUTTON", L"Hỏi lại ở mức Thấp", WS_TABSTOP | BS_PUSHBUTTON, kIdFaster);
    ShowWindow(g_faster, SW_HIDE);
    g_labelOutput = child(L"STATIC", L"Kết quả", 0, kIdLabelOutput);
    SendMessageW(g_labelOutput, WM_SETFONT, (WPARAM)g_boldFont, TRUE);
    g_output = child(L"EDIT", L"", WS_TABSTOP | WS_VSCROLL | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL, kIdOutput, WS_EX_CLIENTEDGE);
    SendMessageW(g_output, EM_SETLIMITTEXT, 0, 0);
    SetWindowLongPtrW(g_output, GWLP_USERDATA, SetWindowLongPtrW(g_output, GWLP_WNDPROC, (LONG_PTR)editProc));
    g_pictureView = CreateWindowExW(WS_EX_CLIENTEDGE, kPictureClassName, L"Ảnh đã tạo", WS_CHILD | WS_CLIPSIBLINGS, 0, 0, 10, 10, g_window,
                                    (HMENU)(INT_PTR)kIdPicture, GetModuleHandleW(NULL), NULL);
    g_savePicture = child(L"BUTTON", L"Lưu vào Downloads", WS_TABSTOP | BS_PUSHBUTTON, kIdSavePicture);
    g_revealPicture = child(L"BUTTON", L"Hiện file ảnh", WS_TABSTOP | BS_PUSHBUTTON, kIdRevealPicture);
    g_prevResult = child(L"BUTTON", L"Bản trước", WS_TABSTOP | BS_PUSHBUTTON, kIdPrevResult);
    g_continue = child(L"BUTTON", L"Chỉnh tiếp", WS_TABSTOP | BS_PUSHBUTTON, kIdContinue);
    ShowWindow(g_pictureView, SW_HIDE);
    ShowWindow(g_savePicture, SW_HIDE);
    ShowWindow(g_revealPicture, SW_HIDE);
    ShowWindow(g_prevResult, SW_HIDE);
    ShowWindow(g_continue, SW_HIDE);
    g_insert = child(L"BUTTON", L"Chèn vào ứng dụng (Ctrl+Shift+Enter)", WS_TABSTOP | BS_PUSHBUTTON, kIdInsert);
    g_copy = child(L"BUTTON", L"Sao chép và đóng (Ctrl+Shift+C)", WS_TABSTOP | BS_PUSHBUTTON, kIdCopy);
    layout();
    return true;
}

//The shortcut was pressed and its keys are up: look at what is selected, then open
void openAfterRelease() {
    g_pendingOpen = false;
    //the program in front now is where the answer goes
    HWND target = GetForegroundWindow();
    std::wstring selection;
    if (vAICopySelection)
        TextInserter::copySelection(selection);
    if (!create())
        return;
    g_target = target;
    g_hadSelection = !selection.empty();

    stopRequest();
    g_state = Idle;
    g_activePreset = -1;
    g_result.clear();
    g_previousResult.clear();
    g_failure.clear();
    forgetPicture();
    fillProviders();
    showModel();
    setOutputText(L"");
    SetWindowTextW(g_input, toEdit(selection).c_str());
    SendMessageW(g_input, EM_EMPTYUNDOBUFFER, 0, 0);
    SendMessageW(g_output, EM_EMPTYUNDOBUFFER, 0, 0);
    setStatus(L"");
    if (g_hadSelection) {
        SetWindowTextW(g_context, (L"Đang chọn " + std::to_wstring(selection.size()) +
                                   L" ký tự. Gõ yêu cầu ở dòng đầu, ví dụ \"Dịch sang tiếng Anh\", hoặc bấm một kiểu chuyển đổi. Câu trả lời sẽ thay chữ đã chọn.").c_str());
        SendMessageW(g_input, EM_SETSEL, 0, 0); //the cursor in front of the selection, to write the instruction
        //a line of its own for the instruction
        SendMessageW(g_input, EM_REPLACESEL, FALSE, (LPARAM)L"\r\n");
        SendMessageW(g_input, EM_SETSEL, 0, 0);
    } else {
        SetWindowTextW(g_context, L"Gõ điều bạn muốn viết, hoặc dán một đoạn văn rồi bấm một kiểu chuyển đổi. Câu trả lời sẽ được chèn vào chỗ bạn đang gõ.");
    }
    updateButtons();

    const vai::Provider& provider = AISettings::provider();
    if (!AISettings::isReady(provider)) {
        std::wstring name = AIText::displayName(provider);
        g_state = Failed;
        setStatus(provider.needsKey ? L"Chưa có API key của " + name + L". Bấm \"Cài đặt AI...\" để nhập."
                                    : L"Chưa cài đặt xong " + name + L". Bấm \"Cài đặt AI...\".");
    }

    //in the middle of the screen the user is working on
    HMONITOR monitor = MonitorFromWindow(g_target ? g_target : GetDesktopWindow(), MONITOR_DEFAULTTONEAREST);
    MONITORINFO info = {sizeof(info)};
    GetMonitorInfoW(monitor, &info);
    RECT rect;
    GetWindowRect(g_window, &rect);
    int width = rect.right - rect.left, height = rect.bottom - rect.top;
    int x = info.rcWork.left + ((info.rcWork.right - info.rcWork.left) - width) / 2;
    int y = info.rcWork.top + ((info.rcWork.bottom - info.rcWork.top) - height) / 3;
    SetWindowPos(g_window, HWND_TOPMOST, x, y, 0, 0, SWP_NOSIZE | SWP_SHOWWINDOW);
    TextInserter::activateWindow(g_window);
    SetFocus(g_input);
}

} // namespace

namespace AIAssistant {

bool isVisible() {
    return g_window && IsWindowVisible(g_window);
}

void hide() {
    if (!g_window)
        return;
    AIPresetManager::close();
    stopRequest();
    g_state = Idle;
    g_activePreset = -1;
    ShowWindow(g_window, SW_HIDE);
    clearTexts(); //nothing typed or received is kept
}

void toggle() {
    if (isVisible()) {
        hide();
        return;
    }
    if (g_pendingOpen)
        return;
    g_pendingOpen = true;
    TextInserter::runWhenKeysReleased(openAfterRelease);
}

} // namespace AIAssistant

//
//  App.h
//  VOpenKey AI, Linux
//
//  What the parts of the program share: the settings, the names, and what a menu, a shortcut or the command line can ask for.
//
#pragma once
#include <functional>
#include <string>
#include <vector>
#include "../../engine/Engine.h"
#include "Storage.h"

#define VOK_APP_NAME "VOpenKey AI"
#define VOK_APP_ID "vn.io.lssoft.vopenkey"

//--- settings (App.cpp); those of the typing engine are declared in Engine.h
extern int vShowOnStartup, vRunAtStartup, vCheckNewVersion, vUseWhiteIcon, vAlwaysPreedit;
extern int vSuggestEnabled, vSuggestNextWord, vSuggestLearn, vSuggestCompounds, vSuggestTabAccepts, vMacroConfirm;
extern int vSuggestExclusionsEnabled, vSuggestTransparency, vSuggestHoverTransparency;
extern int vSnippetsEnabled, vCaseBarAuto, vCapsLockToast, vAIEnabled, vAICopySelection, vDonationAcknowledged;
extern int vSnippetHotKey, vCaseBarHotKey, vRestoreHotKey, vAIHotKey, vDictionaryHotKey;
extern int convertToolHotKey;

namespace App {

enum Action {
    OpenSnippets, ToggleCaseBar, RestoreWord, OpenAI, OpenDictionary, QuickConvert, OpenControlPanel, OpenFeatures, OpenMacros,
    OpenConvert, OpenAISettings, OpenDonation, OpenAbout, SwitchLanguage, Quit
};

void loadSettings();
void resetTypingSettings();            //"Cài đặt gốc"
void run(Action action);
bool runNamed(const std::string& name); //from the command line: "snippets", "ai"...
void setRunAtStartup(bool on);
void openUri(const std::string& uri);  //a page or a folder, in the program the user has for it
std::string version();

/// Something the menu, the icon or an open window shows was changed: they are told, once, from the main loop.
void changed();
void onChange(const std::function<void()>& listener);

void saveMacros();
void macrosChanged();
void setInputType(int type);
void setCodeTable(int table);
void setCheckSpelling(bool on);

} // namespace App

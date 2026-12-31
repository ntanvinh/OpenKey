//
//  Suggestion.h
//  VOpenKey AI, Linux
//
//  The suggestion bar: joins the word being typed (Typing.cpp) with the portable suggestion engine (engine/SuggestSession) and the bar.
//
#pragma once
#include <string>
#include <vector>
#include "../../engine/SuggestSession.h"

namespace Suggestion {

void start();
void stop();
void applySettings();                    //after a setting, the code table or the abbreviations changed

bool isActive();
bool isShowing();
void reset();
void keyProcessed(vsuggest::KeyKind kind, const std::string& word, const std::string& raw, const std::string& macro);
bool accept(int slot, const std::string& currentWord, std::string& text, size_t& eraseCount);
bool spaceAdjustmentPending();
int spaceAdjustment(unsigned int character);
void caretMoved();
void applicationActivated(const std::string& app);
void setFieldPrivate(bool isPrivate);    //the field asked not to be remembered

std::vector<std::string> excludedApps();
std::vector<std::string> defaultExcludedApps();
void setExcludedApps(const std::vector<std::string>& names);
bool isExcluded(const std::string& app);
void setTransparency(int percent);
void setHoverTransparency(int percent);
void preview();                          //shows the bar with a few words, for the options window

void reloadDictionaries();
void forgetLearnedWords();
void openDictionaryFolder();
void saveLearning();

} // namespace Suggestion

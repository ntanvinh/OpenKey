//
//  Dictionary.h
//  VOpenKey AI, Linux
//
//  The offline dictionaries: those that are installed (DictionaryService.cpp) and the window that looks words up (Dictionary.cpp).
//
#pragma once
#include <functional>
#include <string>
#include <vector>
#include "../../engine/DictStore.h"

namespace Dictionary {

/// Opens the window, with `text` (a selection) looked up.
void show(const std::string& text = std::string());
void showManager();                     //on the page of the dictionaries

} // namespace Dictionary

namespace DictionaryService {

struct Item {
    std::string id, name, shortName, badge, sourceLang, license, description, sizeText, status, error;
    int priority = 1000;
    bool recommended = false, custom = false, installed = false, enabled = false, downloading = false;
    double progress = 0;
    unsigned long long words = 0;
};

void start();
void stop();
void onUpdate(const std::function<void()>& listener);   //called in the main loop
std::vector<Item> all();
bool hasInstalled();
void download(const std::string& id);
void cancel(const std::string& id);
void setEnabled(const std::string& id, bool enabled);
void remove(const std::string& id);
void import(const std::string& path, const std::function<void(bool ok, const std::string& message)>& done);

std::vector<vdict::SearchItem> search(const std::string& query, const std::string& filter);
std::vector<vdict::SearchItem> lookup(const std::vector<std::string>& words, const std::string& filter);
std::vector<vdict::DefinitionSection> definitions(const vdict::SearchItem& item, const std::string& filter);
vdict::DictUserState& userState();
void saveUserState();

} // namespace DictionaryService

//
//  AIUserPresets.cpp
//  VOpenKey
//
#include "AIUserPresets.h"
#include "MiniJson.h"

#include <algorithm>

namespace vpreset {

const size_t UserPresets::kMaxPinned;
const size_t UserPresets::kMaxCustom;

static bool isBlank(const std::string& text) {
    return text.find_first_not_of(" \t\r\n") == std::string::npos;
}

//a title and a summary are one line: a line break that was pasted in would break the button
static std::string oneLine(std::string text) {
    for (size_t i = 0; i < text.size(); i++)
        if ((unsigned char)text[i] < 0x20)
            text[i] = ' ';
    return text;
}

static UserPreset cleaned(const UserPreset& preset) {
    UserPreset result = preset;
    result.title = oneLine(preset.title);
    result.summary = oneLine(preset.summary);
    return result;
}

bool UserPreset::usable() const {
    return !isBlank(title) && !isBlank(instruction);
}

bool UserPresets::load(const std::string& fileText, const std::vector<std::string>& systemIds) {
    system_ = std::set<std::string>(systemIds.begin(), systemIds.end());
    pinned_.clear();
    custom_.clear();
    vjson::Value root;
    if (!vjson::parse(fileText, root) || !root.isObject())
        return false;
    const std::vector<vjson::Value>& list = root["customPresets"].items();
    for (size_t i = 0; i < list.size(); i++) {
        UserPreset preset;
        preset.id = list[i]["id"].stringOr("");
        preset.title = list[i]["title"].stringOr("");
        preset.summary = list[i]["summary"].stringOr("");
        preset.instruction = list[i]["instruction"].stringOr("");
        add(preset);
    }
    const std::vector<vjson::Value>& pins = root["pinnedIds"].items();
    for (size_t i = 0; i < pins.size(); i++)
        pin(pins[i].stringOr(""));
    return true;
}

std::string UserPresets::serialize() const {
    vjson::Value root = vjson::Value::object();
    root.set("version", vjson::Value::number(1));
    vjson::Value pins = vjson::Value::array();
    for (size_t i = 0; i < pinned_.size(); i++)
        pins.push(vjson::Value::string(pinned_[i]));
    root.set("pinnedIds", pins);
    vjson::Value list = vjson::Value::array();
    for (size_t i = 0; i < custom_.size(); i++) {
        vjson::Value item = vjson::Value::object();
        item.set("id", vjson::Value::string(custom_[i].id));
        item.set("title", vjson::Value::string(custom_[i].title));
        item.set("summary", vjson::Value::string(custom_[i].summary));
        item.set("instruction", vjson::Value::string(custom_[i].instruction));
        list.push(item);
    }
    root.set("customPresets", list);
    return vjson::write(root, true);
}

const UserPreset* UserPresets::find(const std::string& id) const {
    for (size_t i = 0; i < custom_.size(); i++)
        if (custom_[i].id == id)
            return &custom_[i];
    return NULL;
}

std::vector<std::string> UserPresets::favorites() const {
    std::vector<std::string> ids = pinned_;
    for (size_t i = 0; i < custom_.size(); i++)
        if (!isPinned(custom_[i].id))
            ids.push_back(custom_[i].id);
    return ids;
}

bool UserPresets::isPinned(const std::string& id) const {
    return std::find(pinned_.begin(), pinned_.end(), id) != pinned_.end();
}

bool UserPresets::pin(const std::string& id) {
    if (!canPinMore() || isPinned(id) || (system_.count(id) == 0 && find(id) == NULL))
        return false;
    pinned_.push_back(id);
    return true;
}

bool UserPresets::unpin(const std::string& id) {
    std::vector<std::string>::iterator at = std::find(pinned_.begin(), pinned_.end(), id);
    if (at == pinned_.end())
        return false;
    pinned_.erase(at);
    return true;
}

bool UserPresets::movePinned(const std::string& id, int delta) {
    std::vector<std::string>::iterator at = std::find(pinned_.begin(), pinned_.end(), id);
    if (at == pinned_.end() || delta == 0)
        return false;
    const long from = (long)(at - pinned_.begin()), to = from + delta;
    if (to < 0 || to >= (long)pinned_.size())
        return false;
    const std::string moved = *at;            //`id` may be the very string of the list
    pinned_.erase(at);
    pinned_.insert(pinned_.begin() + to, moved);
    return true;
}

bool UserPresets::add(const UserPreset& preset) {
    if (!canAddMore() || preset.id.empty() || system_.count(preset.id) != 0 || find(preset.id) != NULL)
        return false;
    custom_.push_back(cleaned(preset));
    return true;
}

bool UserPresets::update(const UserPreset& preset) {
    for (size_t i = 0; i < custom_.size(); i++) {
        if (custom_[i].id != preset.id)
            continue;
        custom_[i] = cleaned(preset);
        return true;
    }
    return false;
}

bool UserPresets::remove(const std::string& id) {
    for (size_t i = 0; i < custom_.size(); i++) {
        if (custom_[i].id != id)
            continue;
        unpin(id);
        custom_.erase(custom_.begin() + (long)i);
        return true;
    }
    return false;
}

} // namespace vpreset

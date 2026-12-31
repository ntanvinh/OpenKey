//
//  AISettings.cpp
//  VOpenKey AI, Linux
//
#include "AISettings.h"
#include "App.h"
#include "AIKeyStore.h"
#include "AIText.h"
#include "AIAgentRunner.h"
#include "../../engine/AIAgent.h"

namespace {

std::string perProvider(const vai::Provider& provider, const char* what) {
    return "AI." + provider.id + "." + what;
}

std::string trim(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r' || s[a] == '\n')) a++;
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r' || s[b - 1] == '\n')) b--;
    return s.substr(a, b - a);
}

//an empty value, or the value the service has itself, is not kept: the service's own then follows when it changes
void saveOrForget(const std::string& name, const std::string& value, const std::string& builtIn) {
    std::string trimmed = trim(value);
    if (trimmed.empty() || trimmed == builtIn)
        Settings::remove(name);
    else
        Settings::setText(name.c_str(), trimmed);
}

} // namespace

namespace AISettings {

std::string defaultSystemPrompt() {
    return
        "Bạn là trợ lý viết văn bản. Làm đúng yêu cầu của người dùng và chỉ trả về nội dung được yêu cầu, "
        "không mở đầu, không giải thích thêm, không đặt trong dấu ngoặc kép hay khối code trừ khi được yêu cầu. "
        "Giữ ngôn ngữ của người dùng, trừ khi họ yêu cầu ngôn ngữ khác. "
        "Khi được yêu cầu làm thơ, bài thơ phải có tối thiểu 4 câu, mỗi câu một dòng.";
}

std::string systemPrompt() {
    std::string saved = Settings::getText("AI.systemPrompt");
    return saved.empty() ? defaultSystemPrompt() : saved;
}

void setSystemPrompt(const std::string& prompt) {
    saveOrForget("AI.systemPrompt", prompt, defaultSystemPrompt());
}

std::string providerId() {
    std::string saved = Settings::getText("AI.provider");
    return vai::findProvider(saved) ? saved : vai::defaultProvider().id;
}

void setProviderId(const std::string& id) {
    if (vai::findProvider(id))
        Settings::setText("AI.provider", id);
}

const vai::Provider& provider() {
    const vai::Provider* found = vai::findProvider(providerId());
    return found ? *found : vai::defaultProvider();
}

std::string baseUrlFor(const vai::Provider& provider) {
    std::string saved = Settings::getText(perProvider(provider, "baseURL"));
    return saved.empty() ? provider.baseUrl : saved;
}

void setBaseUrl(const vai::Provider& provider, const std::string& baseUrl) {
    saveOrForget(perProvider(provider, "baseURL"), baseUrl, provider.baseUrl);
}

std::string modelFor(const vai::Provider& provider) {
    std::string saved = Settings::getText(perProvider(provider, "model"));
    return saved.empty() ? provider.model : saved;
}

void setModel(const vai::Provider& provider, const std::string& model) {
    saveOrForget(perProvider(provider, "model"), model, provider.model);
}

std::string defaultImagePrompt() {
    return vai::agent::defaultImagePromptTemplate();
}

std::string imagePrompt() {
    std::string saved = Settings::getText("AI.imagePrompt");
    return saved.empty() ? defaultImagePrompt() : saved;
}

void setImagePrompt(const std::string& text) {
    saveOrForget("AI.imagePrompt", text, defaultImagePrompt());
}

bool canMakeImages(const vai::Provider& provider) {
    const vai::agent::Agent* program = vai::agent::find(provider.id);
    return program != NULL && program->canMakeImages && isReady(provider);
}

std::string programFor(const vai::Provider& provider) {
    return Settings::getText(perProvider(provider, "program"));
}

void setProgram(const vai::Provider& provider, const std::string& path) {
    saveOrForget(perProvider(provider, "program"), path, std::string());
}

std::string effortFor(const vai::Provider& provider) {
    return Settings::getText(perProvider(provider, "effort"));
}

void setEffort(const vai::Provider& provider, const std::string& effort) {
    saveOrForget(perProvider(provider, "effort"), effort, std::string());
}

bool isReady(const vai::Provider& provider) {
    const vai::agent::Agent* program = vai::agent::find(provider.id);
    if (program != NULL)
        return !AIAgentRunner::findProgram(*program, programFor(provider)).empty();
    if (provider.needsKey && !AIKeyStore::hasKeyForProvider(provider.id))
        return false;
    vai::AddressProblem problem;
    return !vai::cleanBaseUrl(baseUrlFor(provider), problem).empty() && !modelFor(provider).empty();
}

bool configurationFor(const vai::Provider& provider, bool requireModel, vai::Config& out, std::string& reason) {
    const vai::agent::Agent* program = vai::agent::find(provider.id);
    if (program != NULL) {
        //a program of the computer: no address, no key, and no model needed (the program has its own default)
        std::string executable = AIAgentRunner::findProgram(*program, programFor(provider));
        out = vai::Config();
        out.provider = provider;
        if (executable.empty()) {
            reason = AIText::forError(vai::Error(vai::ErrorCode::NoProgram, "không tìm thấy"), out);
            return false;
        }
        out.executable = executable;
        out.model = modelFor(provider);
        out.effort = effortFor(provider);
        out.systemPrompt = systemPrompt();
        return true;
    }
    vai::AddressProblem problem;
    std::string address = vai::cleanBaseUrl(baseUrlFor(provider), problem);
    if (address.empty()) {
        reason = AIText::forAddressProblem(problem);
        return false;
    }
    std::string model = modelFor(provider);
    if (requireModel && model.empty()) {
        reason = "Chưa chọn model. Vào Cài đặt AI để nhập tên model.";
        return false;
    }
    std::string key = AIKeyStore::keyForProvider(provider.id);
    if (provider.needsKey && key.empty()) {
        vai::Config forText;
        forText.provider = provider;
        reason = AIText::forError(vai::Error(vai::ErrorCode::NoKey), forText);
        return false;
    }
    out = vai::Config();
    out.provider = provider;
    out.baseUrl = address;
    out.model = model;
    out.key = key;
    out.systemPrompt = systemPrompt();
    return true;
}

void resetToDefaults() {
    Settings::remove("AI.provider");
    Settings::remove("AI.systemPrompt");
    Settings::remove("AI.imagePrompt");
    const std::vector<vai::Provider>& all = vai::providers();
    for (size_t i = 0; i < all.size(); i++) {
        Settings::remove(perProvider(all[i], "baseURL"));
        Settings::remove(perProvider(all[i], "model"));
        Settings::remove(perProvider(all[i], "program"));
        Settings::remove(perProvider(all[i], "effort"));
    }
}

} // namespace AISettings

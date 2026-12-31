//
//  DictionaryService.cpp
//  VOpenKey AI, Linux
//
//  Everything here belongs to the main loop, except the download and the compiling of a dictionary: they work on copies and hand their
//  result over.
//
#include "Dictionary.h"
#include "App.h"
#include "Http.h"
#include "Ui.h"
#include "../../engine/DictCatalog.h"
#include "../../engine/MiniJson.h"
#include <map>
#include <stdio.h>
#include <sys/stat.h>
#include <thread>
#include <unistd.h>

namespace {

struct Installed {
    std::string id, name, shortName, badge;
    int priority = 250;
    bool enabled = true, custom = false;
    unsigned entryCount = 0;
    unsigned long long fileBytes = 0;
};

struct Job {
    Http::Cancel cancel;
    double progress = 0;
    std::string status = "Đang chuẩn bị tải...";
};

bool g_started = false;
std::vector<vdict::CatalogEntry> g_catalog;
std::map<std::string, Installed> g_installed;
std::map<std::string, std::string> g_errors;
std::map<std::string, Job> g_jobs;
vdict::DictEngine g_engine;
vdict::DictUserState g_userState;
std::function<void()> g_listener;

std::string folder() {
    return Storage::subFolder("LookupDictionaries");
}

std::string pathOf(const std::string& id) {
    std::string safe = id;
    for (char& c : safe) {
        if (c == '/' || c == '\\' || c == ':' || c == '.')
            c = '_';
    }
    return folder() + "/" + safe + ".vdict";
}

unsigned long long sizeOf(const std::string& path) {
    struct stat info;
    return stat(path.c_str(), &info) == 0 ? (unsigned long long)info.st_size : 0;
}

void notify() {
    if (g_listener)
        g_listener();
}

void save() {
    vjson::Value root = vjson::Value::object(), installed = vjson::Value::object();
    root.set("version", vjson::Value::number(1));
    for (const std::pair<const std::string, Installed>& one : g_installed) {
        const Installed& e = one.second;
        vjson::Value o = vjson::Value::object();
        o.set("id", vjson::Value::string(e.id));
        o.set("name", vjson::Value::string(e.name));
        o.set("shortName", vjson::Value::string(e.shortName));
        o.set("badge", vjson::Value::string(e.badge));
        o.set("priority", vjson::Value::number(e.priority));
        o.set("enabled", vjson::Value::boolean(e.enabled));
        o.set("entryCount", vjson::Value::number(e.entryCount));
        o.set("fileBytes", vjson::Value::number((double)e.fileBytes));
        o.set("custom", vjson::Value::boolean(e.custom));
        installed.set(one.first, o);
    }
    root.set("installed", installed);
    Storage::writeFile(folder() + "/state.json", vjson::write(root, true));
}

void load() {
    g_userState.loadFromJson(Storage::readFile(folder() + "/dictionary-state.json"));
    vjson::Value root;
    if (!vjson::parse(Storage::readFile(folder() + "/state.json"), root))
        return;
    for (const std::pair<std::string, vjson::Value>& one : root["installed"].members()) {
        const vjson::Value& v = one.second;
        if (!Storage::exists(pathOf(one.first)))
            continue;
        Installed e;
        e.id = one.first;
        e.name = v["name"].stringOr(e.id);
        e.shortName = v["shortName"].stringOr(e.name);
        e.badge = v["badge"].asString();
        e.priority = (int)v["priority"].asNumber(250);
        e.enabled = v["enabled"].asBool(true);
        e.entryCount = (unsigned)v["entryCount"].asNumber(0);
        e.fileBytes = (unsigned long long)v["fileBytes"].asNumber(0);
        e.custom = v["custom"].asBool(false);
        g_installed[e.id] = e;
    }
}

void reloadEngine() {
    std::vector<vdict::DictionarySpec> specs;
    for (const std::pair<const std::string, Installed>& one : g_installed) {
        const Installed& e = one.second;
        if (!e.enabled || !Storage::exists(pathOf(e.id)))
            continue;
        vdict::DictionarySpec spec;
        spec.vdictPath = pathOf(e.id);
        spec.dictId = e.id;
        spec.displayName = e.name;
        spec.shortName = e.shortName;
        spec.badge = e.badge;
        spec.priority = e.priority;
        specs.push_back(spec);
    }
    g_engine.setDictionaries(specs);
}

void progress(const std::string& id, double fraction, const std::string& status) {
    Ui::later([id, fraction, status]() {
        std::map<std::string, Job>::iterator job = g_jobs.find(id);
        if (job == g_jobs.end())
            return;
        job->second.progress = fraction;
        job->second.status = status;
        notify();
    });
}

bool allowedAddress(const std::string& url) {
    return url.compare(0, 8, "https://") == 0 || url.compare(0, 17, "http://127.0.0.1:") == 0 || url.compare(0, 17, "http://localhost:") == 0;
}

//One file of a dictionary, in the worker
bool downloadFile(const vdict::CatalogEntry& entry, size_t index, const std::string& path, const Http::Cancel& cancel, std::string& error) {
    const vdict::CatalogFile& file = entry.files[index];
    if (!allowedAddress(file.url)) {
        error = "Địa chỉ tải không hợp lệ.";
        return false;
    }
    FILE* out = fopen(path.c_str(), "wb");
    if (!out) {
        error = "Không tạo được tệp tạm khi tải.";
        return false;
    }
    unsigned long long written = 0;
    int shown = -1;
    bool diskProblem = false;
    Http::Request request;
    request.url = file.url;
    request.followRedirects = true;
    request.received = [&](const char* bytes, size_t count) {
        if (fwrite(bytes, 1, count, out) != count) {
            diskProblem = true;
            return false;
        }
        written += count;
        double part = file.sizeBytes > 0 ? MIN(1.0, (double)written / (double)file.sizeBytes) : 0.5;
        double overall = ((double)index + part) / (double)entry.files.size() * 0.9;
        if ((int)(overall * 100) != shown) {
            shown = (int)(overall * 100);
            progress(entry.id, overall, "Đang tải " + std::to_string(shown) + "%...");
        }
        return true;
    };
    Http::Result result = Http::perform(request, cancel);
    if (fclose(out) != 0)
        diskProblem = true;
    if (cancel->load())
        return false;
    if (diskProblem)
        error = "Lỗi ghi đĩa.";
    else if (result.status != 0 && (result.status < 200 || result.status >= 300))
        error = "Máy chủ trả về lỗi HTTP " + std::to_string(result.status) + ".";
    else if (!result.error.empty())
        error = written > 0 ? "Mất kết nối trong khi tải xuống." : "Không kết nối được máy chủ tải từ điển.";
    return error.empty();
}

void downloadWorker(const vdict::CatalogEntry entry, const Http::Cancel cancel, const std::string staging, const std::string target) {
    std::string error;
    bool ok = !entry.files.empty();
    for (size_t i = 0; ok && i < entry.files.size(); i++) {
        gchar* name = g_path_get_basename(entry.files[i].name.c_str());
        ok = downloadFile(entry, i, staging + "/" + name, cancel, error);
        g_free(name);
    }
    unsigned entries = 0;
    if (ok) {
        progress(entry.id, 0.93, "Đang lập chỉ mục từ điển...");
        vdict::CompileMetadata meta;
        meta.dictId = entry.id;
        meta.displayName = entry.name;
        meta.shortName = entry.shortName;
        meta.badge = entry.badge;
        meta.sourceLang = entry.sourceLang;
        meta.targetLang = entry.targetLang;
        meta.author = entry.author;
        meta.license = entry.license;
        std::string made = staging + "/made.vdict";
        ok = entry.files.size() == 1 ? vdict::compileLocalPathToFile(staging + "/" + entry.files[0].name, meta, made, &error)
                                     : vdict::compileDirectoryToFile(staging, meta, made, &error);
        if (!ok && error.empty())
            error = "Dữ liệu từ điển tải về không hợp lệ.";
        vdict::VdictReader reader;
        if (ok && reader.openFile(made))
            entries = reader.info().entryCount;
        reader.close();
        if (ok && rename(made.c_str(), target.c_str()) != 0) {
            ok = false;
            error = "Lỗi ghi đĩa.";
        }
    }
    Storage::removeTree(staging);
    Ui::later([entry, cancel, ok, error, entries]() {
        g_jobs.erase(entry.id);
        if (ok && !cancel->load()) {
            Installed e;
            e.id = entry.id;
            e.name = entry.name;
            e.shortName = entry.shortName;
            e.badge = entry.badge;
            e.priority = entry.priority;
            e.entryCount = entries;
            e.fileBytes = entry.downloadBytes;
            g_installed[e.id] = e;
            g_errors.erase(e.id);
            save();
            reloadEngine();
        } else if (!cancel->load()) {
            g_errors[entry.id] = error;
        }
        notify();
    });
}

} // namespace

namespace DictionaryService {

void start() {
    if (g_started)
        return;
    g_started = true;
    vdict::parseCatalog(Storage::resourceText("catalog.json"), g_catalog);
    load();
    reloadEngine();
}

void stop() {
    for (std::pair<const std::string, Job>& job : g_jobs)
        job.second.cancel->store(true);
}

void onUpdate(const std::function<void()>& listener) {
    g_listener = listener;
}

std::vector<Item> all() {
    start();
    std::vector<Item> items;
    for (const vdict::CatalogEntry& c : g_catalog) {
        Item item;
        item.id = c.id;
        item.name = c.name;
        item.shortName = c.shortName;
        item.badge = c.badge;
        item.sourceLang = c.sourceLang;
        item.license = c.license;
        item.description = c.description;
        item.sizeText = vdict::formatByteSize(c.downloadBytes);
        item.priority = c.priority;
        item.recommended = c.recommended;
        std::map<std::string, Installed>::const_iterator installed = g_installed.find(c.id);
        item.installed = installed != g_installed.end();
        item.enabled = item.installed && installed->second.enabled;
        item.words = item.installed && installed->second.entryCount ? installed->second.entryCount : c.headwordCount;
        std::map<std::string, Job>::const_iterator job = g_jobs.find(c.id);
        item.downloading = job != g_jobs.end();
        item.progress = item.downloading ? job->second.progress : 0;
        if (g_errors.count(c.id))
            item.error = g_errors[c.id];
        item.status = item.downloading ? job->second.status : !item.installed ? "Chưa tải" : item.enabled ? "Đã cài & đang bật" : "Đã cài (tạm tắt)";
        items.push_back(item);
    }
    for (const std::pair<const std::string, Installed>& one : g_installed) {
        const Installed& e = one.second;
        if (vdict::findCatalogEntry(g_catalog, e.id))
            continue;
        Item item;
        item.id = e.id;
        item.name = e.name;
        item.shortName = e.shortName;
        item.badge = e.badge.empty() ? "FILE" : e.badge;
        item.license = "Người dùng tự nhập";
        item.description = "Từ điển StarDict hoặc FVDP đã nhập từ máy tính.";
        item.sizeText = e.fileBytes > 0 ? vdict::formatByteSize(e.fileBytes) : "Trên máy";
        item.priority = e.priority;
        item.custom = item.installed = true;
        item.enabled = e.enabled;
        item.words = e.entryCount;
        item.status = e.enabled ? "Đã nhập & đang bật" : "Đã nhập (tạm tắt)";
        items.push_back(item);
    }
    return items;
}

bool hasInstalled() {
    start();
    return !g_installed.empty();
}

void download(const std::string& id) {
    start();
    const vdict::CatalogEntry* entry = vdict::findCatalogEntry(g_catalog, id);
    if (!entry || g_jobs.count(id))
        return;
    g_errors.erase(id);
    Job job;
    job.cancel = Http::newCancel();
    g_jobs[id] = job;
    std::string staging = folder() + "/.staging_" + id;
    Storage::removeTree(staging);
    staging = Storage::subFolder("LookupDictionaries/.staging_" + id);
    std::thread(downloadWorker, *entry, job.cancel, staging, pathOf(id)).detach();
    notify();
}

void cancel(const std::string& id) {
    std::map<std::string, Job>::iterator job = g_jobs.find(id);
    if (job != g_jobs.end())
        job->second.cancel->store(true);
}

void setEnabled(const std::string& id, bool enabled) {
    if (!g_installed.count(id))
        return;
    g_installed[id].enabled = enabled;
    save();
    reloadEngine();
    notify();
}

void remove(const std::string& id) {
    cancel(id);
    g_installed.erase(id);
    g_errors.erase(id);
    reloadEngine(); //lets go of the file
    unlink(pathOf(id).c_str());
    save();
    notify();
}

void import(const std::string& path, const std::function<void(bool, const std::string&)>& done) {
    start();
    std::string id = "custom-" + std::to_string(g_get_real_time() / 1000);
    std::string target = pathOf(id);
    std::thread([path, done, id, target]() {
        gchar* base = g_path_get_basename(path.c_str());
        std::string stem = base;
        g_free(base);
        size_t dot = stem.find_last_of('.');
        if (dot != std::string::npos && dot > 0)
            stem.resize(dot);
        vdict::CompileMetadata meta;
        meta.dictId = id;
        meta.shortName = stem;
        meta.badge = "FILE";
        std::string error;
        bool ok = vdict::compileLocalPathToFile(path, meta, target, &error);
        Installed e;
        e.id = id;
        e.name = stem;
        gchar* cut = g_utf8_substring(stem.c_str(), 0, MIN(16, g_utf8_strlen(stem.c_str(), -1)));
        e.shortName = cut;
        g_free(cut);
        e.badge = "FILE";
        e.custom = true;
        vdict::VdictReader reader;
        if (ok && reader.openFile(target)) {
            e.entryCount = reader.info().entryCount;
            if (!reader.info().displayName.empty() && reader.info().displayName != id)
                e.name = reader.info().displayName;
        }
        e.fileBytes = sizeOf(target);
        Ui::later([ok, error, e, done]() {
            if (ok) {
                g_installed[e.id] = e;
                save();
                reloadEngine();
            }
            notify();
            done(ok, ok ? "Đã nhập \"" + e.name + "\"" : error.empty() ? "Không đọc được tệp hoặc thư mục từ điển StarDict." : error);
        });
    }).detach();
}

std::vector<vdict::SearchItem> search(const std::string& query, const std::string& filter) {
    start();
    return g_engine.search(query, filter, 80);
}

std::vector<vdict::SearchItem> lookup(const std::vector<std::string>& words, const std::string& filter) {
    std::vector<vdict::SearchItem> found;
    for (const std::string& word : words) {
        std::vector<vdict::SearchItem> hits = g_engine.search(word, filter, 5);
        if (hits.empty() && !filter.empty())
            hits = g_engine.search(word, "", 5);
        const vdict::SearchItem* match = !hits.empty() && hits[0].isExact ? &hits[0] : NULL;
        for (const vdict::SearchItem& hit : hits) {
            if (vdict::lowercaseUtf8(hit.headword) == vdict::lowercaseUtf8(word)) {
                match = &hit;
                break;
            }
        }
        if (match)
            found.push_back(*match);
    }
    return found;
}

std::vector<vdict::DefinitionSection> definitions(const vdict::SearchItem& item, const std::string& filter) {
    return g_engine.loadDefinitions(item, filter);
}

vdict::DictUserState& userState() {
    start();
    return g_userState;
}

void saveUserState() {
    Storage::writeFile(folder() + "/dictionary-state.json", g_userState.toJson());
}

} // namespace DictionaryService

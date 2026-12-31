//
//  Updater.cpp
//  VOpenKey AI, Linux
//
//  Asks GitHub for the newest release, as the macOS app does. A package of the system is not replaced by the program itself: the user is
//  told, and the page to download from is opened.
//
#include "Panels.h"
#include "App.h"
#include "Http.h"
#include "Ui.h"
#include "../../engine/MiniJson.h"
#include <thread>

namespace {

const char kNewest[] = "https://api.github.com/repos/ntanvinh/OpenKey/releases/latest";
const char kPage[] = "https://github.com/ntanvinh/OpenKey/releases/latest";
const int kFirstDelay = 15, kRetryDelay = 10 * 60, kNextDelay = 6 * 60 * 60; //seconds

bool g_asking = false;
std::string g_offered;      //a version the user was asked about already, in this run

std::vector<int> numbers(const std::string& version) {
    std::vector<int> result;
    int a = 0, b = 0, c = 0;
    char more;
    if (sscanf(version.c_str(), "%d.%d.%d%c", &a, &b, &c, &more) == 3)
        result = {a, b, c};
    return result;
}

//The version of the newest release that has a package for this system; empty when there is none
std::string packageVersion(const std::string& answer) {
    vjson::Value root;
    if (!vjson::parse(answer, root) || !root.isObject())
        return std::string();
    std::string version = root["tag_name"].asString();
    if (!version.empty() && version[0] == 'v')
        version.erase(0, 1);
    if (numbers(version).empty())
        return std::string();
    const std::vector<vjson::Value>& files = root["assets"].items();
    for (size_t i = 0; i < files.size(); i++) {
        if (files[i]["name"].asString() == "VOpenKey-" + version + "-linux-amd64.deb")
            return version;
    }
    return std::string();
}

void ask(const std::function<void(bool answered, const std::string& newVersion)>& done) {
    if (g_asking)
        return;
    g_asking = true;
    std::thread([done]() {
        Http::Request request;
        request.url = kNewest;
        request.headers.push_back(std::make_pair("Accept", "application/vnd.github+json"));
        request.idleTimeout = 20;
        Http::Result result = Http::perform(request, Http::newCancel());
        bool answered = result.error.empty() && result.status == 200;
        std::string version = answered ? packageVersion(result.body) : std::string();
        if (!(numbers(version) > numbers(App::version())))
            version.clear();
        Ui::later([done, answered, version]() {
            g_asking = false;
            done(answered, version);
        });
    }).detach();
}

void offer(GtkWidget* parent, const std::string& version) {
    if (Ui::confirm(parent, "Có phiên bản mới", "VOpenKey AI " + version + " đã có. Bạn đang dùng bản " + App::version() +
                    ". Mở trang tải về?", "Mở trang tải", false))
        App::openUri(kPage);
}

void schedule(int seconds) {
    Ui::after(seconds * 1000, []() {
        if (!vCheckNewVersion || g_asking) {
            schedule(kFirstDelay);
            return;
        }
        ask([](bool answered, const std::string& version) {
            schedule(answered ? kNextDelay : kRetryDelay);
            if (!version.empty() && version != g_offered) {
                g_offered = version;
                offer(NULL, version);
            }
        });
    });
}

} // namespace

namespace Updater {

void start() {
    schedule(kFirstDelay);
}

void checkNow(GtkWidget* parent) {
    ask([parent](bool answered, const std::string& version) {
        if (!version.empty())
            offer(parent, version);
        else if (answered)
            Ui::message(parent, "Kiểm tra bản mới", "Bạn đang dùng phiên bản mới nhất!");
        else
            Ui::message(parent, "Kiểm tra bản mới", "Không kiểm tra được phiên bản mới. Hãy kiểm tra kết nối mạng rồi thử lại.", true);
    });
}

} // namespace Updater

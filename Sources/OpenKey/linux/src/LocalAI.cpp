//
//  LocalAI.cpp
//  VOpenKey AI, Linux
//
#include "LocalAI.h"
#include "AIClient.h"
#include "AISettings.h"
#include "App.h"
#include "../../engine/MiniJson.h"
#include <gio/gunixfdlist.h>
#include <glib/gstdio.h>
#include <algorithm>
#include <condition_variable>
#include <map>
#include <math.h>
#include <mutex>
#include <signal.h>
#include <string.h>
#include <sys/prctl.h>
#include <sys/statvfs.h>
#include <sys/wait.h>
#include <thread>
#include <unistd.h>

using std::string;

namespace {

const char* const kServer = "http://127.0.0.1:11434";
const char* const kRelease = "https://api.github.com/repos/ollama/ollama/releases/latest";
const char* const kDownloads = "https://github.com/ollama/ollama/releases/download/";
const double kGiB = 1073741824.0;
const unsigned long long kWorkingSpace = 1610612736ULL;                 //the conversation and the buffers, over the size of the model
//Measured with 0.40: 1.8 GB to download, 2.7 GB unpacked with what NVIDIA cards need and 60 MB without
const unsigned long long kPackage = 1800000000ULL, kUnpacked = 2800000000ULL, kUnpackedWithoutCuda = 100000000ULL;
const unsigned long long kDiskMargin = 3000000000ULL, kDiskComfort = 10000000000ULL;
const unsigned long long kLightForProcessor = 3600000000ULL;            //a larger model is slow without a graphics card, whatever the memory
const int kStartSeconds = 90, kTrySeconds = 300;
const int kRetryDelays[] = {3, 6, 10, 15, 20, 30, 30, 30};              //the n-th failure in a row that brought nothing

string trimmed(const string& text) {
    size_t first = text.find_first_not_of(" \t\r\n"), last = text.find_last_not_of(" \t\r\n");
    return first == string::npos ? string() : text.substr(first, last - first + 1);
}

string format(const char* pattern, ...) G_GNUC_PRINTF(1, 2);
string format(const char* pattern, ...) {
    va_list values;
    va_start(values, pattern);
    gchar* made = g_strdup_vprintf(pattern, values);
    va_end(values);
    string text = made;
    g_free(made);
    return text;
}

//what a file of /proc or /sys says; they have no size, g_file_get_contents reads them all the same
string line(const string& path) {
    return trimmed(Storage::readFile(path));
}

string output(const std::vector<string>& command) {
    std::vector<gchar*> arguments;
    for (const string& one : command)
        arguments.push_back((gchar*)one.c_str());
    arguments.push_back(NULL);
    gchar* text = NULL;
    int status = -1;
    if (!g_spawn_sync(NULL, arguments.data(), NULL, (GSpawnFlags)(G_SPAWN_SEARCH_PATH | G_SPAWN_STDERR_TO_DEV_NULL), NULL, NULL, &text, NULL, &status, NULL))
        return string();
    string result = status == 0 && text ? text : "";
    g_free(text);
    return result;
}

string ownFolder() {
    return Storage::dataFolder() + "/ollama";
}

string modelsFolder() {
    const gchar* custom = g_getenv("OLLAMA_MODELS");
    return custom && custom[0] == '/' ? string(custom) : string(g_get_home_dir()) + "/.ollama/models";
}

//the folder that will be made there may not exist yet
unsigned long long freeSpace(string path) {
    struct statvfs disk;
    while (path.size() > 1 && statvfs(path.c_str(), &disk) != 0)
        path = path.substr(0, std::max<size_t>(1, path.rfind('/')));
    return statvfs(path.c_str(), &disk) == 0 ? (unsigned long long)disk.f_bavail * disk.f_frsize : 0;
}

// --- what Ollama says -------------------------------------------------------------------------------------------------------

Http::Result ask(const string& method, const string& path, const string& body, long seconds, const Http::Cancel& cancel,
                 const std::function<bool(const char*, size_t)>& received = nullptr) {
    Http::Request request;
    request.method = method;
    request.url = kServer + path;
    request.body = body;
    if (!body.empty())
        request.headers.push_back(std::make_pair("Content-Type", "application/json"));
    request.idleTimeout = seconds;
    request.received = received;
    return Http::perform(request, cancel);
}

string json(const std::vector<std::pair<string, vjson::Value> >& members) {
    vjson::Value object = vjson::Value::object();
    for (const std::pair<string, vjson::Value>& member : members)
        object.set(member.first, member.second);
    return vjson::write(object, false);
}

//empty: no server answers. `other`: something answers, and it is not Ollama
string serverVersion(bool* other = NULL) {
    Http::Result result = ask("GET", "/api/version", "", 3, Http::newCancel());
    vjson::Value root;
    string version = result.error.empty() && result.status == 200 && vjson::parse(result.body, root) ? root["version"].asString() : string();
    if (other)
        *other = version.empty() && result.status != 0;
    return version;
}

bool says(const string& message, const std::initializer_list<const char*>& signs) {
    gchar* lower = g_ascii_strdown(message.c_str(), -1);
    bool found = false;
    for (const char* sign : signs)
        found = found || strstr(lower, sign);
    g_free(lower);
    return found;
}

bool isNetwork(const string& message) {
    return message.find("EOF") != string::npos ||
        says(message, {"connection reset", "connection refused", "timeout", "timed out", "deadline exceeded", "no such host", "dial tcp", "broken pipe",
                       "tls", "network is unreachable", "no route to host", "stalled", "max retries exceeded", "unexpected"});
}

//the addresses in a message are signed: what is after the question mark is a credential of the library
string inWords(const string& message) {
    if (says(message, {"file does not exist", "not found"}))
        return "Không tìm thấy model này trong thư viện Ollama. Kiểm tra lại tên.";
    if (says(message, {"no space left"}))
        return "Ổ đĩa đã hết chỗ trống. Hãy dọn ổ đĩa rồi thử lại.";
    GRegex* address = g_regex_new("(https?://[^\\s\"?]+)\\?[^\\s\"]*", (GRegexCompileFlags)0, (GRegexMatchFlags)0, NULL);
    gchar* clean = g_regex_replace(address, message.c_str(), -1, 0, "\\1", (GRegexMatchFlags)0, NULL);
    string detail = Ui::oneLine(clean ? clean : "", 260);
    g_free(clean);
    g_regex_unref(address);
    return (isNetwork(message) ? "Mất kết nối mạng khi tải model. Chi tiết: " : "Ollama báo lỗi: ") + detail;
}

string problemOf(const Http::Result& result, const char* otherwise) {
    if (!result.error.empty())
        return "Không kết nối được tới Ollama trên máy.";
    if (result.status == 200)
        return string();
    if (result.status == 404)
        return "Model này không còn trong máy.";
    vjson::Value root;
    string message = vjson::parse(result.body, root) ? root["error"].asString() : string();
    return message.empty() ? otherwise : inWords(message);
}

std::vector<std::pair<string, unsigned long long> > modelsAt(const char* path) {
    std::vector<std::pair<string, unsigned long long> > models;
    Http::Result result = ask("GET", path, "", 10, Http::newCancel());
    vjson::Value root;
    if (result.error.empty() && result.status == 200 && vjson::parse(result.body, root)) {
        for (const vjson::Value& one : root["models"].items())
            models.push_back(std::make_pair(one["name"].asString(), (unsigned long long)one["size"].asNumber()));
    }
    return models;
}

//manifests/registry.ollama.ai/<namespace>/<name>/<tag>: Ollama writes it last, when the model is complete
void findManifests(const string& folder, const string& name, int depth, std::set<string>& tags) {
    GDir* dir = g_dir_open(folder.c_str(), 0, NULL);
    while (const gchar* entry = dir ? g_dir_read_name(dir) : NULL) {
        string path = folder + "/" + entry;
        if (depth == 2)
            tags.insert(name + ":" + entry);
        else if (depth == 0)
            findManifests(path, strcmp(entry, "library") == 0 ? "" : string(entry) + "/", 1, tags);
        else
            findManifests(path, name + entry, 2, tags);
    }
    if (dir)
        g_dir_close(dir);
}

std::set<string> downloadedModels(bool serverRuns) {
    std::set<string> tags;
    findManifests(modelsFolder() + "/manifests/registry.ollama.ai", "", 0, tags);
    if (serverRuns) { //a service of the system keeps its models somewhere else
        for (const std::pair<string, unsigned long long>& model : modelsAt("/api/tags"))
            tags.insert(model.first);
    }
    return tags;
}

string withVersion(const string& tag) {
    return tag.find(':') == string::npos ? tag + ":latest" : tag;
}

// --- the server ---------------------------------------------------------------------------------------------------------------

GPid g_server = 0;                      //main thread only

//In the main thread: the kernel ends the server when the thread that started it ends, so it never outlives this program, even a killed one
string launch() {
    if (g_server)
        return string();
    string file = LocalAI::program();
    if (file.empty())
        return "Chưa cài Ollama trên máy. Hãy cài trong Cài đặt AI > Cài AI chạy trên máy.";
    gchar* arguments[] = {(gchar*)file.c_str(), (gchar*)"serve", NULL};
    gchar** environment = g_environ_setenv(g_get_environ(), "OLLAMA_HOST", "127.0.0.1:11434", TRUE);    //this computer only
    environment = g_environ_setenv(environment, "OLLAMA_KEEP_ALIVE", "10m", FALSE);                     //then the model leaves the memory
    GError* error = NULL;
    gboolean started = g_spawn_async(g_get_home_dir(), arguments, environment,
                                     (GSpawnFlags)(G_SPAWN_DO_NOT_REAP_CHILD | G_SPAWN_STDOUT_TO_DEV_NULL | G_SPAWN_STDERR_TO_DEV_NULL),
                                     [](gpointer) { setpgid(0, 0); prctl(PR_SET_PDEATHSIG, SIGTERM); }, NULL, &g_server, &error);
    g_strfreev(environment);
    if (!started) {
        string problem = string("Không chạy được Ollama: ") + error->message;
        g_error_free(error);
        g_server = 0;
        return problem;
    }
    g_child_watch_add(g_server, [](GPid pid, gint, gpointer) {
        if (g_server == pid)
            g_server = 0;
        g_spawn_close_pid(pid);
        App::changed();
    }, NULL);
    return string();
}

//Runs something in the main loop and waits for what it answers; from another thread
template <typename T> T inMain(const std::function<T()>& action) {
    struct Answer { std::mutex lock; std::condition_variable ready; bool there = false; T value; };
    std::shared_ptr<Answer> answer = std::make_shared<Answer>();
    Ui::later([answer, action]() {
        T value = action();
        std::lock_guard<std::mutex> guard(answer->lock);
        answer->value = value;
        answer->there = true;
        answer->ready.notify_one();
    });
    std::unique_lock<std::mutex> guard(answer->lock);
    answer->ready.wait(guard, [answer]() { return answer->there; });
    return answer->value;
}

// --- the installation ---------------------------------------------------------------------------------------------------------

LocalAI::Progress g_progress;
std::vector<std::function<void()> > g_listeners;
Http::Cancel g_run;                     //of the installation that runs
int g_awake = -1;                       //while this file is open the computer does not go to sleep

void tellListeners() {
    for (const std::function<void()>& listener : g_listeners)
        listener();
}

void keepAwake(bool on) {
    if (g_awake >= 0) {
        close(g_awake);
        g_awake = -1;
    }
    GDBusConnection* bus = on ? g_bus_get_sync(G_BUS_TYPE_SYSTEM, NULL, NULL) : NULL;
    if (!bus)
        return;
    GUnixFDList* files = NULL;
    GVariant* reply = g_dbus_connection_call_with_unix_fd_list_sync(bus, "org.freedesktop.login1", "/org/freedesktop/login1", "org.freedesktop.login1.Manager",
        "Inhibit", g_variant_new("(ssss)", "idle:sleep", VOK_APP_NAME, "Cài AI chạy trên máy", "block"), G_VARIANT_TYPE("(h)"), G_DBUS_CALL_FLAGS_NONE,
        2000, NULL, &files, NULL, NULL);
    if (reply) {
        gint32 index = 0;
        g_variant_get(reply, "(h)", &index);
        g_awake = g_unix_fd_list_get(files, index, NULL);
        g_variant_unref(reply);
    }
    g_clear_object(&files);
    g_object_unref(bus);
}

//One installation: the steps one after the other, in a thread of its own. What it says is heard only while it is the one that runs.
class Installation {
public:
    Installation(const LocalAI::Model& model, const Http::Cancel& cancel) : model(model), cancel(cancel) {}

    void run() {
        string problem;
        LocalAI::Step step = LocalAI::InstallProgram;
        bool ok = installProgram(problem) && (step = LocalAI::StartServer, startServer(problem)) && (step = LocalAI::DownloadModel, download(problem)) &&
                  (step = LocalAI::TryModel, tryModel(problem));
        LocalAI::Model chosen = model;
        AIClient::deliver(cancel, [ok, step, problem, chosen]() {
            g_progress.running = false;
            g_progress.succeeded = ok;
            g_progress.steps[ok ? LocalAI::UseModel : step].state = ok ? LocalAI::State::Done : LocalAI::State::Failed;
            g_progress.steps[ok ? LocalAI::UseModel : step].detail = ok ? "Trợ lý AI sẽ dùng model này" : problem;
            if (ok) {
                const vai::Provider* ollama = vai::findProvider("ollama");
                AISettings::setBaseUrl(*ollama, "");            //the usual address is the one of the server that was started
                AISettings::setModel(*ollama, chosen.tag);
                AISettings::setProviderId(ollama->id);
                App::changed();
            }
            g_run.reset();
            keepAwake(false);
            tellListeners();
        });
    }

private:
    LocalAI::Model model;
    Http::Cancel cancel;

    bool stopped() const { return cancel->load(); }

    void tell(LocalAI::Step step, LocalAI::State state, const string& detail, double fraction = -1) {
        AIClient::deliver(cancel, [step, state, detail, fraction]() {
            g_progress.steps[step].state = state;
            g_progress.steps[step].detail = detail;
            g_progress.steps[step].fraction = fraction;
            tellListeners();
        });
    }

    bool installProgram(string& problem) {
        tell(LocalAI::InstallProgram, LocalAI::State::Running, "Đang tìm Ollama trên máy");
        if (!serverVersion().empty() || !LocalAI::program().empty()) {
            tell(LocalAI::InstallProgram, LocalAI::State::Done, "Máy đã có Ollama");
            return true;
        }
        tell(LocalAI::InstallProgram, LocalAI::State::Running, "Đang tìm bản Ollama mới nhất");
        string url, sha;
        unsigned long long size = 0;
        if (!findRelease(url, sha, size, problem))
            return false;
        string work = Storage::dataFolder() + "/ollama-install";
        Storage::removeTree(work);
        if (g_mkdir_with_parents((work + "/new").c_str(), 0700) != 0) {
            problem = "Không tạo được thư mục để tải Ollama.";
            return false;
        }
        bool ok = fetch(url, work + "/ollama.tar.zst", sha, size, problem) && unpack(work, problem);
        Storage::removeTree(work);
        if (ok)
            tell(LocalAI::InstallProgram, LocalAI::State::Done, "Đã cài Ollama, đúng mã SHA-256 của bản chính thức");
        return ok;
    }

    bool findRelease(string& url, string& sha, unsigned long long& size, string& problem) {
#if defined(__x86_64__)
        const string file = "ollama-linux-amd64.tar.zst";
#elif defined(__aarch64__)
        const string file = "ollama-linux-arm64.tar.zst";
#else
        problem = "Ollama không có bản cho loại máy này.";
        return false;
#endif
        Http::Request request;
        request.url = kRelease;
        request.headers.push_back(std::make_pair("Accept", "application/vnd.github+json"));
        request.idleTimeout = 20;
        Http::Result result = Http::perform(request, cancel);
        vjson::Value root;
        if (!result.error.empty() || result.status != 200 || !vjson::parse(result.body, root)) {
            problem = "Không hỏi được GitHub bản Ollama mới nhất. Kiểm tra mạng rồi thử lại sau ít phút.";
            return false;
        }
        for (const vjson::Value& asset : root["assets"].items()) {
            if (asset["name"].asString() != file)
                continue;
            url = asset["browser_download_url"].asString();
            size = (unsigned long long)asset["size"].asNumber();
            string digest = asset["digest"].asString();
            sha = digest.compare(0, 7, "sha256:") == 0 ? digest.substr(7) : "";
        }
        if (url.compare(0, strlen(kDownloads), kDownloads) != 0 || sha.size() != 64 || size == 0) {
            problem = "Trang phát hành của Ollama không cho biết mã kiểm tra của file, nên VOpenKey AI không cài. Bạn có thể tự cài Ollama từ ollama.com.";
            return false;
        }
        return true;
    }

    bool fetch(const string& url, const string& path, const string& sha, unsigned long long size, string& problem) {
        FILE* file = fopen(path.c_str(), "wb");
        if (!file) {
            problem = "Không ghi được file tải về.";
            return false;
        }
        GChecksum* checksum = g_checksum_new(G_CHECKSUM_SHA256);
        unsigned long long done = 0;
        gint64 told = 0;
        bool written = true;
        Http::Request request;
        request.url = url;
        request.followRedirects = true;         //GitHub sends to its file server, over https only (Http.cpp)
        request.received = [&](const char* bytes, size_t count) {
            written = fwrite(bytes, 1, count, file) == count;
            g_checksum_update(checksum, (const guchar*)bytes, (gssize)count);
            done += count;
            if (g_get_monotonic_time() - told > 200000) {
                told = g_get_monotonic_time();
                tell(LocalAI::InstallProgram, LocalAI::State::Running, "Đang tải Ollama: " + LocalAI::formatBytes(done) + " / " + LocalAI::formatBytes(size),
                     std::min(1.0, (double)done / (double)size));
            }
            return written && done <= size;
        };
        Http::Result result = Http::perform(request, cancel);
        written = fclose(file) == 0 && written;
        bool same = sha == g_checksum_get_string(checksum);
        g_checksum_free(checksum);
        if (!written)
            problem = "Không ghi được file tải về. Ổ đĩa còn chỗ trống không?";
        else if (done <= size && (!result.error.empty() || result.status != 200))
            problem = "Mất kết nối khi tải Ollama. Hãy bấm Cài đặt để thử lại.";
        else if (done != size || !same)
            problem = "File tải về không khớp mã SHA-256 mà GitHub công bố, nên đã bị xoá và không được cài. Hãy thử lại.";
        return problem.empty();
    }

    bool unpack(const string& work, string& problem) {
        tell(LocalAI::InstallProgram, LocalAI::State::Running, "Đúng mã SHA-256. Đang giải nén");
        std::vector<string> command = {"tar", "--zstd", "--no-same-owner", "-xf", work + "/ollama.tar.zst", "-C", work + "/new"};
        if (LocalAI::thisComputer().graphicsMemory == 0)        //2.5 GB that only an NVIDIA card uses
            command.push_back("--exclude=lib/ollama/cuda_*");
        output(command);
        string made = work + "/new/bin/ollama";
        if (!g_file_test(made.c_str(), G_FILE_TEST_IS_REGULAR) || !g_file_test(made.c_str(), G_FILE_TEST_IS_EXECUTABLE)) {
            problem = "Không giải nén được Ollama. Kiểm tra gói zstd đã được cài và ổ đĩa còn chỗ trống.";
            return false;
        }
        if (stopped())
            return false;
        Storage::removeTree(ownFolder());
        if (g_rename((work + "/new").c_str(), ownFolder().c_str()) != 0) {
            problem = "Không chuyển được Ollama vào thư mục của VOpenKey AI.";
            return false;
        }
        return true;
    }

    bool startServer(string& problem) {
        tell(LocalAI::StartServer, LocalAI::State::Running, "Đang khởi động Ollama (lần đầu có thể mất một lúc)");
        problem = LocalAI::ensureServer(cancel);
        if (problem.empty())
            tell(LocalAI::StartServer, LocalAI::State::Done, "Ollama đang chạy trên máy bạn");
        return problem.empty();
    }

    bool download(string& problem) {
        tell(LocalAI::DownloadModel, LocalAI::State::Running, "Đang kiểm tra model đã có trên máy");
        if (downloadedModels(true).count(withVersion(model.tag))) {
            tell(LocalAI::DownloadModel, LocalAI::State::Done, "Model đã có sẵn trên máy");
            return true;
        }
        const size_t tries = G_N_ELEMENTS(kRetryDelays);
        unsigned long long best = 0, atLastFailure = 0;
        size_t failures = 0;
        while (!stopped()) {
            bool again = false;
            problem = pull(best, again);
            if (problem.empty()) {
                tell(LocalAI::DownloadModel, LocalAI::State::Done, "Đã tải xong " + model.name);
                return true;
            }
            if (!again)
                return false;
            if (best > atLastFailure + 5000000)
                failures = 0;                   //it moved forward since the last failure
            atLastFailure = best;
            if (failures == tries) {
                problem += "\nĐã thử lại nhiều lần mà không tải thêm được. Kiểm tra mạng rồi bấm Cài đặt để tải tiếp: phần đã tải được giữ nguyên.";
                return false;
            }
            int wait = kRetryDelays[failures++];
            tell(LocalAI::DownloadModel, LocalAI::State::Running,
                 format("Mất kết nối khi tải model. Tự thử lại sau %d giây (lần %d/%d); phần đã tải được giữ nguyên.", wait, (int)failures, (int)tries),
                 model.bytes ? (double)best / (double)model.bytes : -1);
            for (int i = 0; i < wait * 10 && !stopped(); i++)
                g_usleep(100000);
        }
        return false;
    }

    //One try. Ollama answers with a line of JSON for each thing it does, and continues a download that was cut
    string pull(unsigned long long& best, bool& again) {
        std::map<string, std::pair<double, double> > layers;
        std::vector<std::pair<gint64, double> > samples;
        string rest, error;
        bool success = false;
        gint64 told = 0;
        std::function<bool(const string&)> read = [&](const string& text) {
            vjson::Value object;
            if (trimmed(text).empty())
                return true;
            if (!vjson::parse(text, object) || !object.isObject()) {
                error = "Ollama trả về dữ liệu không hợp lệ khi tải model.";
                return false;
            }
            if (object["error"].isString()) {
                error = inWords(object["error"].asString());
                again = isNetwork(object["error"].asString()) && !says(object["error"].asString(), {"file does not exist", "no space left"});
                return false;
            }
            string status = object["status"].asString();
            success = success || status == "success";
            if (!object["total"].isNumber()) {
                tell(LocalAI::DownloadModel, LocalAI::State::Running, status.compare(0, 9, "verifying") == 0 ? "Đang kiểm tra file tải về" : "Đang xử lý");
                return true;
            }
            layers[object["digest"].asString()] = std::make_pair(object["completed"].asNumber(), object["total"].asNumber());
            double done = 0, total = 0;
            for (const auto& layer : layers) {
                done += layer.second.first;
                total += layer.second.second;
            }
            total = std::max(total, (double)model.bytes);
            best = std::max(best, (unsigned long long)done);
            gint64 now = g_get_monotonic_time();
            if (now - told > 200000) {
                told = now;
                samples.push_back(std::make_pair(now, done));
                while (samples.size() > 2 && now - samples[1].first > 8 * G_USEC_PER_SEC)
                    samples.erase(samples.begin());
                tell(LocalAI::DownloadModel, LocalAI::State::Running, detailOf(done, total, samples), total > 0 ? std::min(1.0, done / total) : -1);
            }
            return true;
        };
        Http::Result result = ask("POST", "/api/pull", json({{"model", vjson::Value::string(model.tag)}, {"stream", vjson::Value::boolean(true)}}), 120, cancel,
                                  [&](const char* bytes, size_t count) {
            rest.append(bytes, count);
            size_t end;
            while ((end = rest.find('\n')) != string::npos) {
                string text = rest.substr(0, end);
                rest.erase(0, end + 1);
                if (!read(text))
                    return false;
            }
            return rest.size() < (1u << 20);
        });
        if (error.empty() && !rest.empty())
            read(rest);
        if (!error.empty() || success)
            return error;
        if (result.error.empty() && result.status != 200) {
            vjson::Value root;
            string message = vjson::parse(result.body, root) ? root["error"].asString() : string();
            again = isNetwork(message);
            return message.empty() ? format("Ollama trả về lỗi %ld khi tải model.", result.status) : inWords(message);
        }
        again = true;
        return "Quá trình tải bị ngắt giữa chừng.";
    }

    //"1,2 GB / 4,7 GB (26%) · 11 MB/giây · còn khoảng 5 phút"
    static string detailOf(double done, double total, const std::vector<std::pair<gint64, double> >& samples) {
        string text = "Đang tải: " + LocalAI::formatBytes((unsigned long long)done) + " / " + LocalAI::formatBytes((unsigned long long)total) +
                      format(" (%.0f%%)", total > 0 ? done / total * 100 : 0);
        double seconds = (double)(samples.back().first - samples.front().first) / G_USEC_PER_SEC, bytes = done - samples.front().second;
        if (seconds < 2 || bytes <= 0)
            return text;
        double remaining = (total - done) / (bytes / seconds);
        text += " · " + LocalAI::formatBytes((unsigned long long)(bytes / seconds)) + "/giây";
        return text + (remaining >= 90 ? format(" · còn khoảng %.0f phút", ceil(remaining / 60)) : format(" · còn khoảng %.0f giây", std::max(5.0, ceil(remaining / 5) * 5)));
    }

    bool tryModel(string& problem) {
        tell(LocalAI::TryModel, LocalAI::State::Running, "Đang nạp model vào bộ nhớ và hỏi thử một câu (lần đầu hơi lâu)");
        struct Reply { std::atomic<bool> over{false}; string text, message; gint64 first = 0; };
        std::shared_ptr<Reply> reply = std::make_shared<Reply>();
        gint64 started = g_get_monotonic_time();
        string tag = model.tag;
        AIClient::Request request = inMain<AIClient::Request>([reply, tag]() {
            vai::Config config;
            config.provider = *vai::findProvider("ollama");
            config.baseUrl = string(kServer) + "/v1";
            config.model = tag;
            config.systemPrompt = "Trả lời thật ngắn bằng tiếng Việt.";
            AIClient::Callbacks callbacks;
            callbacks.text = [reply](const string& piece) {
                if (!reply->first)
                    reply->first = g_get_monotonic_time();
                reply->text += piece;
            };
            callbacks.done = [reply](const vai::Error& error, const string& message) {
                if (!error.ok())
                    reply->message = message;
                reply->over = true;
            };
            AIClient::Request made = AIClient::generate(config, "Chào bạn, bạn khỏe không?", callbacks, reply->message);
            if (!made)
                reply->over = true;
            return made;
        });
        while (!reply->over && !stopped() && g_get_monotonic_time() - started < kTrySeconds * G_USEC_PER_SEC)
            g_usleep(100000);
        bool over = reply->over;
        AIClient::cancel(request);
        if (stopped())
            return false;
        if (!over)
            problem = "Model đã tải xong nhưng không trả lời trong 5 phút. Hãy chọn model nhỏ hơn.";
        else if (!reply->message.empty())
            problem = "Model đã tải xong nhưng chạy thử không được: " + reply->message;
        else {
            string answered = format("Model trả lời sau %.1f giây", (double)(reply->first - started) / G_USEC_PER_SEC);
            std::replace(answered.begin(), answered.end(), '.', ',');
            tell(LocalAI::TryModel, LocalAI::State::Done, answered);
        }
        return problem.empty();
    }
};

LocalAI::Fit fitOf(const LocalAI::Model& model, const LocalAI::Hardware& hardware) {
    double needed = (double)(model.bytes + kWorkingSpace), memory = (double)hardware.memory;
    if (needed <= (double)hardware.graphicsMemory * 0.9)
        return LocalAI::Fit::Smooth;
    if (needed > memory * 0.5)
        return LocalAI::Fit::TooBig;
    return needed <= memory * 0.35 && model.bytes <= kLightForProcessor ? LocalAI::Fit::Smooth : LocalAI::Fit::Tight;
}

} // namespace

namespace LocalAI {

string formatBytes(unsigned long long bytes) {
    string text = bytes >= 999500000ULL ? format(bytes >= 100000000000ULL ? "%.0f GB" : "%.1f GB", (double)bytes / 1e9) : format("%.0f MB", (double)bytes / 1e6);
    std::replace(text.begin(), text.end(), '.', ',');
    return text;
}

Hardware thisComputer() {
    Hardware hardware;
    std::map<string, string> processor, memory;
    for (std::pair<const char*, std::map<string, string>*> file : {std::make_pair("/proc/cpuinfo", &processor), std::make_pair("/proc/meminfo", &memory)}) {
        gchar** lines = g_strsplit(Storage::readFile(file.first).c_str(), "\n", -1);
        for (gchar** one = lines; *one; one++) {
            if (gchar* colon = strchr(*one, ':'))
                (*file.second)[trimmed(string(*one, colon))] = trimmed(colon + 1);
        }
        g_strfreev(lines);
    }
    hardware.processor = processor["model name"];
    hardware.memory = g_ascii_strtoull(memory["MemTotal"].c_str(), NULL, 10) * 1024;
    hardware.memoryIsFull = g_ascii_strtoull(memory["MemAvailable"].c_str(), NULL, 10) * 1024 < hardware.memory / 8;
    hardware.cores = (int)g_get_num_processors();
    double load = 0;
    if (getloadavg(&load, 1) == 1)
        hardware.load = load / hardware.cores;
    hardware.freeDisk = freeSpace(modelsFolder());
    //"NVIDIA GeForce RTX 5060 Ti, 16311"
    if (g_file_test("/proc/driver/nvidia/version", G_FILE_TEST_EXISTS)) {
        string card = output({"nvidia-smi", "--query-gpu=name,memory.total", "--format=csv,noheader,nounits"});
        card = card.substr(0, card.find('\n'));
        size_t comma = card.rfind(',');
        if (comma != string::npos) {
            hardware.graphics = trimmed(card.substr(0, comma));
            hardware.graphicsMemory = g_ascii_strtoull(card.c_str() + comma + 1, NULL, 10) * 1048576;
        }
    }
    bool battery = false, mains = false;
    GDir* dir = g_dir_open("/sys/class/power_supply", 0, NULL);
    while (const gchar* name = dir ? g_dir_read_name(dir) : NULL) {
        string folder = string("/sys/class/power_supply/") + name;
        battery = battery || (line(folder + "/type") == "Battery" && line(folder + "/status") == "Discharging" && line(folder + "/scope") != "Device");
        mains = mains || (line(folder + "/type") == "Mains" && line(folder + "/online") == "1");
    }
    if (dir)
        g_dir_close(dir);
    hardware.onBattery = battery && !mains;
    return hardware;
}

string summary(const Hardware& hardware) {
    string text = hardware.processor.empty() ? string("Linux") : hardware.processor;
    if (!hardware.graphics.empty())
        text += " · " + hardware.graphics + format(" (%.0f GB)", (double)hardware.graphicsMemory / kGiB);
    return text + format(" · %.0f GB RAM", ceil((double)hardware.memory / kGiB)) + " · ổ đĩa trống " + formatBytes(hardware.freeDisk);
}

const std::vector<Model>& catalog() {
    static std::vector<Model> models;
    if (!models.empty())
        return models;
    vjson::Value root;
    vjson::parse(Storage::resourceText("local-models.json"), root);
    for (const vjson::Value& item : root["models"].items()) {
        Model model;
        model.tag = validTag(item["tag"].asString());
        model.name = item["name"].stringOr(model.tag);
        model.summary = item["summary"].asString();
        model.vietnamese = item["vietnamese"].asString();
        model.bytes = (unsigned long long)item["bytes"].asNumber();
        model.quality = (int)item["quality"].asNumber();
        model.speed = (int)item["speed"].asNumber();
        if (!model.tag.empty() && model.bytes > 0)
            models.push_back(model);
    }
    std::sort(models.begin(), models.end(), [](const Model& a, const Model& b) { return a.bytes < b.bytes; });
    return models;
}

string validTag(const string& text) {
    string name = trimmed(text);
    if (name.size() > 120 || name.find("..") != string::npos ||
        !g_regex_match_simple("^[A-Za-z0-9][A-Za-z0-9._-]*(/[A-Za-z0-9][A-Za-z0-9._-]*){0,2}(:[A-Za-z0-9][A-Za-z0-9._-]*)?$", name.c_str(),
                              G_REGEX_DOLLAR_ENDONLY, (GRegexMatchFlags)0))
        return string();
    return name;
}

void lookUp(const string& tag, const std::function<void(unsigned long long, bool, const string&)>& done) {
    std::thread([tag, done]() {
        string full = withVersion(tag);
        string name = full.substr(0, full.find(':')), version = full.substr(full.find(':') + 1);
        size_t slash = name.find('/');
        unsigned long long bytes = 0;
        bool missing = false;
        string problem;
        if (slash != string::npos && name.find('.') < slash) { //hf.co/...: another library, nobody to ask here
            problem = "Model ở nguồn khác nên không tra được dung lượng.";
        } else {
            Http::Request request;
            request.url = "https://registry.ollama.ai/v2/" + (slash == string::npos ? "library/" + name : name) + "/manifests/" + version;
            request.headers.push_back(std::make_pair("Accept", "application/vnd.docker.distribution.manifest.v2+json"));
            request.idleTimeout = 20;
            Http::Result result = Http::perform(request, Http::newCancel());
            vjson::Value root;
            missing = result.error.empty() && result.status == 404;
            if (missing) {
                problem = "Không tìm thấy model này trong thư viện Ollama. Kiểm tra lại tên và phần sau dấu hai chấm.";
            } else if (!result.error.empty() || result.status != 200 || !vjson::parse(result.body, root) || root["layers"].items().empty()) {
                problem = "Không tra được dung lượng model từ thư viện Ollama.";
            } else {
                bytes = (unsigned long long)root["config"]["size"].asNumber();
                for (const vjson::Value& layer : root["layers"].items())
                    bytes += (unsigned long long)layer["size"].asNumber();
            }
        }
        Ui::later([done, bytes, missing, problem]() { done(bytes, missing, problem); });
    }).detach();
}

Advice advise(const Model& model, const Hardware& hardware, bool installed, bool downloaded) {
    Advice advice;
    bool unknown = model.bytes == 0;
    advice.memoryNeeded = model.bytes + kWorkingSpace;
    advice.fit = unknown ? Fit::Tight : fitOf(model, hardware);
    bool onCard = !unknown && (double)advice.memoryNeeded <= (double)hardware.graphicsMemory * 0.9;
    unsigned long long disk = (downloaded ? 0 : model.bytes) + (installed ? 0 : kPackage + (hardware.graphicsMemory ? kUnpacked : kUnpackedWithoutCuda));
    advice.diskNeeded = disk ? disk + kDiskMargin : 0;
    string ram = format("%.0f GB", ceil((double)hardware.memory / kGiB));
    if (advice.fit == Fit::TooBig)
        advice.blockers.push_back("Model này cần khoảng " + formatBytes(advice.memoryNeeded) + " bộ nhớ khi chạy, quá nhiều so với " + ram +
                                  " RAM của máy. Hãy chọn model nhỏ hơn.");
    if (disk && hardware.freeDisk < advice.diskNeeded)
        advice.blockers.push_back("Ổ đĩa chỉ còn trống " + formatBytes(hardware.freeDisk) + ", cần ít nhất " + formatBytes(advice.diskNeeded) +
                                  " để tải và cài. Hãy dọn bớt ổ đĩa hoặc chọn model nhỏ hơn.");
    else if (disk && hardware.freeDisk - disk < kDiskComfort)
        advice.warnings.push_back("Sau khi cài, ổ đĩa chỉ còn trống khoảng " + formatBytes(hardware.freeDisk - disk) + ".");
    if (unknown)
        advice.warnings.push_back("Chưa biết dung lượng model này nên không đánh giá được máy có chạy nổi không. Model quá nặng làm máy rất chậm hoặc treo.");
    else if (!onCard && advice.fit != Fit::TooBig)
        advice.warnings.push_back(hardware.graphicsMemory ? "Model không vừa bộ nhớ của card đồ hoạ nên chạy một phần bằng CPU và chậm hơn nhiều."
                                                          : "Máy không có card NVIDIA nên model chạy bằng CPU: một câu trả lời có thể mất vài chục giây đến vài phút.");
    if (hardware.memoryIsFull && advice.fit != Fit::TooBig)
        advice.warnings.push_back("Bộ nhớ của máy đang khá đầy. Nên đóng bớt ứng dụng nặng trước khi dùng AI.");
    if (hardware.load >= 0.7)
        advice.warnings.push_back(format("Máy đang bận (mức tải bộ xử lý khoảng %.0f%%): câu trả lời sẽ chậm và các ứng dụng khác bị ì.", hardware.load * 100));
    if (hardware.onBattery)
        advice.warnings.push_back("Máy đang dùng pin. Chạy model rất tốn điện, nên cắm sạc khi dùng.");
    advice.headline = advice.fit == Fit::TooBig ? "Quá nặng cho máy này" : !advice.blockers.empty() ? "Chưa thể cài trên máy này"
                    : unknown ? "Chưa rõ máy có chạy nổi không" : onCard ? "Chạy mượt trên máy này" : advice.fit == Fit::Smooth ? "Chạy được, hơi chậm" : "Chạy được nhưng chậm";
    return advice;
}

const Model* recommended(const Hardware& hardware) {
    const Model* best = NULL;
    for (Fit wanted : {Fit::Smooth, Fit::Tight}) {
        for (const Model& model : catalog()) {
            if (fitOf(model, hardware) != wanted)
                continue;
            //smooth: the best one, the larger of two equal ones; otherwise the smallest
            if (!best || (wanted == Fit::Smooth && model.quality >= best->quality))
                best = &model;
        }
        if (best)
            return best;
    }
    return NULL;
}

string program() {
    for (const string& path : {ownFolder() + "/bin/ollama", string("/usr/local/bin/ollama"), string("/usr/bin/ollama"),
                               string(g_get_home_dir()) + "/.local/bin/ollama"}) {
        if (g_file_test(path.c_str(), G_FILE_TEST_IS_EXECUTABLE) && !g_file_test(path.c_str(), G_FILE_TEST_IS_DIR))
            return path;
    }
    return string();
}

bool isOurAddress(const string& baseUrl) {
    return baseUrl.compare(0, 23, "http://localhost:11434/") == 0 || baseUrl.compare(0, 23, "http://127.0.0.1:11434/") == 0;
}

string ensureServer(const Http::Cancel& cancel) {
    bool other = false;
    if (!serverVersion(&other).empty())
        return string();
    if (other)
        return "Cổng 11434 trên máy đang bị một chương trình khác dùng, không phải Ollama. Hãy tắt chương trình đó rồi thử lại.";
    string problem = inMain<string>(launch);
    if (!problem.empty())
        return problem;
    for (int i = 0; i < kStartSeconds * 2 && !cancel->load(); i++) {
        g_usleep(500000);
        if (!serverVersion().empty())
            return string();
        if (!inMain<bool>([]() { return g_server != 0; }))
            return "Ollama dừng ngay khi khởi động. Chạy \"ollama serve\" trong Terminal để xem lý do.";
    }
    if (cancel->load())
        return "Đã dừng.";
    inMain<bool>([]() { stop(); return true; });
    return "Ollama không trả lời sau khi khởi động. Hãy thử lại, hoặc khởi động lại máy.";
}

void status(const std::function<void(const Status&)>& done) {
    bool ours = g_server != 0;
    std::thread([done, ours]() {
        Status status;
        status.version = serverVersion();
        status.running = !status.version.empty();
        status.installed = status.running || !program().empty();
        status.ours = ours && status.running;
        if (status.running) {
            for (const std::pair<string, unsigned long long>& model : modelsAt("/api/ps"))
                status.loaded += model.second;
        }
        status.models = downloadedModels(status.running);
        Ui::later([done, status]() { done(status); });
    }).detach();
}

void start(const std::function<void(const string&)>& done) {
    std::thread([done]() {
        string problem = ensureServer(Http::newCancel());
        Ui::later([done, problem]() { done(problem); });
    }).detach();
}

void stop() {
    if (!g_server)
        return;
    GPid server = g_server;
    g_server = 0;
    kill(-server, SIGTERM); //with the program that holds the model
}

void unload(const std::function<void(const string&)>& done) {
    std::thread([done]() {
        string problem;
        for (const std::pair<string, unsigned long long>& model : modelsAt("/api/ps")) {
            Http::Result result = ask("POST", "/api/generate", json({{"model", vjson::Value::string(model.first)}, {"keep_alive", vjson::Value::number(0)},
                                                                     {"stream", vjson::Value::boolean(false)}}), 30, Http::newCancel());
            if (problem.empty())
                problem = problemOf(result, "Ollama không giải phóng được model.");
        }
        Ui::later([done, problem]() { done(problem); });
    }).detach();
}

void removeModel(const string& tag, const std::function<void(const string&)>& done) {
    std::thread([tag, done]() {
        string problem = ensureServer(Http::newCancel());
        if (problem.empty())
            problem = problemOf(ask("DELETE", "/api/delete", json({{"model", vjson::Value::string(tag)}}), 30, Http::newCancel()), "Ollama không xoá được model.");
        Ui::later([done, problem]() { done(problem); });
    }).detach();
}

const Progress& progress() {
    return g_progress;
}

void onProgress(const std::function<void()>& listener) {
    g_listeners.push_back(listener);
}

void install(const Model& model) {
    if (g_progress.running)
        return;
    g_progress = Progress();
    g_progress.running = true;
    g_progress.model = model;
    g_run = Http::newCancel();
    keepAwake(true);
    std::shared_ptr<Installation> installation = std::make_shared<Installation>(model, g_run);
    std::thread([installation]() { installation->run(); }).detach();
    tellListeners();
}

void cancel() {
    if (!g_progress.running)
        return;
    AIClient::cancel(g_run); //whatever the thread says later is not heard
    g_progress.running = false;
    g_progress.cancelled = true;
    for (auto& step : g_progress.steps) {
        if (step.state == State::Running) {
            step.state = State::Failed;
            step.detail = "Đã dừng. Phần model đã tải được giữ lại: bấm Cài đặt để tiếp tục.";
        }
    }
    keepAwake(false);
    tellListeners();
}

} // namespace LocalAI

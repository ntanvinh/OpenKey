//
//  AIAgentRunner.cpp
//  VOpenKey AI, Linux
//
#include "AIAgentRunner.h"
#include "AIText.h"
#include "Storage.h"
#include <glib.h>
#include <glib/gstdio.h>
#include <algorithm>
#include <map>
#include <mutex>
#include <thread>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

namespace {

namespace agent = vai::agent;

const int kTimeout = 10 * 60, kListTimeout = 20, kLoginTimeout = 15;    //seconds
const size_t kMaxOutput = 2u << 20;             //an answer of 2 MB is a program gone wrong
const size_t kMaxListing = 8u << 20;
const size_t kMaxErrorOutput = 64 * 1024;
const size_t kMaxArgument = 120000;             //Linux takes 128 KB for one argument

struct Run {
    AIClient::Request request;
    vai::Config config;
    const agent::Agent* program;
    std::string prompt;
    AIClient::Callbacks callbacks;

    bool cancelled() const { return request->load(); }
    std::string say(const vai::Error& error) const { return error.ok() ? std::string() : AIText::forError(error, config); }
    void tell(const std::function<void()>& action) const { AIClient::deliver(request, action); }
};

std::mutex g_lock;
std::map<int, std::vector<agent::Model> > g_models;   //by kind: what the programs said, kept while this program runs

// --- finding the program ------------------------------------------------------------------------------------------------

//A program started by the desktop does not always have the folders that a shell adds to PATH, so the usual ones are listed
std::vector<std::string> searchDirectories() {
    std::vector<std::string> candidates;
    std::string home = g_get_home_dir();
    const char* const relative[] = {"/.local/bin", "/.claude/local", "/.bun/bin", "/.volta/bin", "/.npm-global/bin", "/.yarn/bin", "/.cargo/bin"};
    for (const char* one : relative)
        candidates.push_back(home + one);
    std::string versions = home + "/.nvm/versions/node";
    if (GDir* dir = g_dir_open(versions.c_str(), 0, NULL)) {
        while (const gchar* name = g_dir_read_name(dir))
            candidates.push_back(versions + "/" + name + "/bin");
        g_dir_close(dir);
    }
    const gchar* path = g_getenv("PATH");
    gchar** entries = g_strsplit(path ? path : "", ":", -1);
    for (gchar** entry = entries; *entry; entry++) {
        //a folder that is not written in full would be looked for where this program happens to be running
        if (g_path_is_absolute(*entry))
            candidates.push_back(*entry);
    }
    g_strfreev(entries);
    candidates.push_back("/usr/local/bin");
    std::vector<std::string> directories;
    for (const std::string& candidate : candidates) {
        if (std::find(directories.begin(), directories.end(), candidate) == directories.end() && g_file_test(candidate.c_str(), G_FILE_TEST_IS_DIR))
            directories.push_back(candidate);
    }
    return directories;
}

// --- running it ---------------------------------------------------------------------------------------------------------

struct Outcome {
    std::string problem;        //it did not start: why
    bool tooLong = false;
    int exitCode = 0;
    bool timedOut = false, tooMuch = false, hasText = false;
    std::string output, errorOutput;
    std::string spoken;         //what the program said, for a picture
};

bool noText(const std::string& text) {
    return text.find_first_not_of(" \t\r\n") == std::string::npos;
}

//this program's environment, with a PATH that finds what a script needs (node is next to a script of npm), and no colours
gchar** environmentFor(const std::string& executable) {
    gchar* folder = g_path_get_dirname(executable.c_str());
    std::string path = folder;
    for (const std::string& directory : searchDirectories()) {
        if (directory != folder)
            path += ":" + directory;
    }
    g_free(folder);
    gchar** environment = g_get_environ();
    environment = g_environ_setenv(environment, "PATH", path.c_str(), TRUE);
    environment = g_environ_setenv(environment, "NO_COLOR", "1", TRUE);
    return g_environ_setenv(environment, "TERM", "dumb", TRUE);
}

//`piece` gets the text of the answer as it comes when there is a parser; without one the output is kept
Outcome execute(const Run& run, const std::vector<std::string>& args, const std::string* input, const std::string& directory, agent::OutputParser* parser,
                const std::function<void(const std::string&)>& piece, int timeout, size_t limit) {
    Outcome outcome;
    std::vector<gchar*> arguments(1, (gchar*)run.config.executable.c_str());
    for (const std::string& argument : args) {
        outcome.tooLong = outcome.tooLong || argument.size() > kMaxArgument;
        arguments.push_back((gchar*)argument.c_str());
    }
    arguments.push_back(NULL);
    if (outcome.tooLong)
        return outcome;
    gchar** environment = environmentFor(run.config.executable);
    GPid process = 0;
    int in = -1, out = -1, err = -1;
    GError* error = NULL;
    gboolean started = g_spawn_async_with_pipes(directory.empty() ? "/" : directory.c_str(), arguments.data(), environment, G_SPAWN_DO_NOT_REAP_CHILD,
                                                [](gpointer) { setsid(); }, NULL, &process, &in, &out, &err, &error);
    g_strfreev(environment);
    if (!started) {
        outcome.problem = error->message;
        g_error_free(error);
        return outcome;
    }
    for (int fd : {in, out, err})
        fcntl(fd, F_SETFL, fcntl(fd, F_GETFL) | O_NONBLOCK);

    size_t written = 0, total = 0;
    gint64 now = g_get_monotonic_time(), deadline = now + (gint64)timeout * G_USEC_PER_SEC, ended = 0;
    int status = 0;
    bool killed = false;
    char buffer[8192];
    while (true) {
        if (in >= 0 && (!input || written >= input->size())) {
            close(in);                    //the program sees the end of its input
            in = -1;
        }
        struct pollfd files[3] = {{out, POLLIN, 0}, {err, POLLIN, 0}, {in, POLLOUT, 0}}; //a negative one is skipped
        poll(files, 3, 100);
        if (in >= 0 && files[2].revents) {
            ssize_t count = write(in, input->data() + written, input->size() - written);
            if (count > 0)
                written += (size_t)count;
            else if (errno != EAGAIN)
                written = input->size();  //it does not read any more
        }
        for (int which = 0; which < 2; which++) {
            int& file = which == 0 ? out : err;
            if (file < 0 || !files[which].revents)
                continue;
            ssize_t count = read(file, buffer, sizeof(buffer));
            if (count == 0 || (count < 0 && errno != EAGAIN)) {
                close(file);
                file = -1;
            }
            if (count <= 0)
                continue;
            if (which == 1) {
                if (outcome.errorOutput.size() < kMaxErrorOutput)
                    outcome.errorOutput.append(buffer, (size_t)count);
                continue;
            }
            total += (size_t)count;
            if (total > limit) {
                outcome.tooMuch = true;
            } else if (parser) {
                for (const std::string& text : parser->feed(std::string(buffer, (size_t)count))) {
                    outcome.hasText = outcome.hasText || !noText(text);
                    piece(text);
                }
            } else {
                outcome.output.append(buffer, (size_t)count);
            }
        }
        now = g_get_monotonic_time();
        if (!ended && waitpid(process, &status, WNOHANG) == process)
            ended = now;
        if (!ended && now > deadline)
            outcome.timedOut = true;
        if (!killed && (run.cancelled() || outcome.tooMuch || outcome.timedOut || (ended && now - ended > 500000))) {
            kill(-process, SIGKILL);      //also what it started, which may hold the pipes open
            killed = true;
        }
        if (ended && ((out < 0 && err < 0) || now - ended > 3 * G_USEC_PER_SEC))
            break;
    }
    if (!killed)
        kill(-process, SIGKILL);
    for (int fd : {in, out, err}) {
        if (fd >= 0)
            close(fd);
    }
    outcome.exitCode = WIFEXITED(status) ? WEXITSTATUS(status) : 128 + WTERMSIG(status);
    return outcome;
}

//a folder of its own, empty: what the program can see around it is nothing
std::string makeWorkFolder() {
    gchar* made = g_dir_make_tmp("VOpenKey-agent-XXXXXX", NULL);
    std::string folder = made ? made : "";
    g_free(made);
    return folder;
}

// --- the kinds of run ---------------------------------------------------------------------------------------------------

//Asks the program for its models and keeps them. Claude Code has no such command: its list is fixed.
bool loadModels(const Run& run, std::vector<agent::Model>& models, vai::Error& error) {
    const agent::Agent& program = *run.program;
    if (program.kind == agent::Kind::Claude) {
        models = agent::claudeModels();
        return true;
    }
    std::vector<std::string> args;
    if (!agent::listModelsArguments(program, args)) {
        error = vai::Error(vai::ErrorCode::Empty);
        return false;
    }
    Outcome outcome = execute(run, args, NULL, "", NULL, nullptr, kListTimeout, kMaxListing);
    if (!outcome.problem.empty()) {
        error = vai::Error(vai::ErrorCode::NoProgram, outcome.problem);
        return false;
    }
    models = program.kind == agent::Kind::Codex ? agent::modelsFromCodexCatalog(outcome.output) : agent::modelsFromAntigravityList(outcome.output);
    if (models.empty()) {
        error = vai::Error(vai::ErrorCode::Empty, agent::gistOfErrorOutput(outcome.errorOutput));
        return false;
    }
    std::lock_guard<std::mutex> guard(g_lock);
    g_models[(int)program.kind] = models;
    return true;
}

void doModels(const Run& run) {
    std::vector<agent::Model> models;
    vai::Error error;
    std::vector<std::string> names;
    if (loadModels(run, models, error)) {
        for (const agent::Model& model : models)
            names.push_back(model.id);
    }
    AIClient::Callbacks callbacks = run.callbacks;
    std::string message = run.say(error);
    run.tell([callbacks, names, message]() { callbacks.models(names, message); });
}

//"choose for me" is a light model of the list, and a model of Antigravity stands for several (one by level): the list is asked of the program.
//That may fail: the program then uses its own default.
void resolveModel(const Run& run, std::string& model, std::string& effort) {
    std::vector<agent::Model> models = AIAgentRunner::knownModels(*run.program);
    vai::Error ignored;
    if (models.empty())
        loadModels(run, models, ignored);
    agent::resolve(*run.program, run.config.model, run.config.effort, models, model, effort);
}

//what went wrong, for a program that ran; nothing when it went well
vai::Error errorOf(const Run& run, const Outcome& outcome, const agent::OutputParser& parser, const std::string& model, const std::string& effort) {
    if (outcome.tooLong)
        return vai::Error(vai::ErrorCode::TooMuch, "arguments");
    if (!outcome.problem.empty())
        return vai::Error(vai::ErrorCode::NoProgram, outcome.problem);
    if (outcome.timedOut)
        return vai::Error(vai::ErrorCode::Timeout);
    if (outcome.tooMuch)
        return vai::Error(vai::ErrorCode::TooMuch);
    if (!parser.errorMessage().empty())
        return agent::errorForMessage(*run.program, parser.errorMessage(), outcome.exitCode, model, effort);
    if (outcome.exitCode != 0)
        return agent::errorForMessage(*run.program, !outcome.errorOutput.empty() ? outcome.errorOutput : parser.leftover(), outcome.exitCode, model, effort);
    return vai::Error();
}

void doText(const Run& run) {
    std::string model, effort;
    resolveModel(run, model, effort);
    if (run.cancelled())
        return;
    AIClient::Callbacks callbacks = run.callbacks;
    vai::Error error;
    std::string folder = makeWorkFolder();
    if (folder.empty()) {
        error = vai::Error(vai::ErrorCode::NoProgram, "không tạo được thư mục tạm");
    } else {
        std::vector<std::string> args = agent::arguments(*run.program, model, effort, run.config.systemPrompt, run.prompt, folder);
        std::string input;
        bool viaInput = agent::standardInput(*run.program, run.prompt, run.config.systemPrompt, input);
        agent::OutputParser parser(run.program->output);
        std::function<void(const std::string&)> piece = [&](const std::string& text) {
            if (!text.empty())
                run.tell([callbacks, text]() { callbacks.text(text); });
        };
        Outcome outcome = execute(run, args, viaInput ? &input : NULL, folder, &parser, piece, kTimeout, kMaxOutput);
        Storage::removeTree(folder);
        for (const std::string& text : parser.finish()) { //what was held back: the end of the text, the result of stream-json
            outcome.hasText = outcome.hasText || !noText(text);
            piece(text);
        }
        error = errorOf(run, outcome, parser, model, effort);
        if (error.ok() && !outcome.hasText)
            error = vai::Error(vai::ErrorCode::Empty, agent::gistOfErrorOutput(outcome.errorOutput));
    }
    std::string message = run.say(error);
    run.tell([callbacks, error, message]() { callbacks.done(error, message); });
}

//The files in the folders under generated_images: those of one folder (the thread of a run), or of all of them. A link is never followed.
std::vector<agent::PictureEntry> listPictures(const std::string& generated, const std::string& onlyFolder) {
    std::vector<std::string> folders;
    struct stat info;
    if (!onlyFolder.empty()) {
        folders.push_back(onlyFolder);
    } else if (GDir* dir = g_dir_open(generated.c_str(), 0, NULL)) {
        while (const gchar* name = g_dir_read_name(dir)) {
            if (lstat((generated + "/" + name).c_str(), &info) == 0 && S_ISDIR(info.st_mode))
                folders.push_back(name);
        }
        g_dir_close(dir);
    }
    std::vector<agent::PictureEntry> entries;
    for (const std::string& folder : folders) {
        GDir* dir = g_dir_open((generated + "/" + folder).c_str(), 0, NULL);
        while (const gchar* name = dir ? g_dir_read_name(dir) : NULL) {
            if (lstat((generated + "/" + folder + "/" + name).c_str(), &info) != 0 || !S_ISREG(info.st_mode))
                continue;
            agent::PictureEntry entry;
            entry.folder = folder;
            entry.name = name;
            entry.modified = (long long)info.st_mtim.tv_sec * 1000 + info.st_mtim.tv_nsec / 1000000;
            entries.push_back(entry);
        }
        if (dir)
            g_dir_close(dir);
    }
    return entries;
}

//The picture a run made: in the folder of its thread, or else the newest one written since it started. Empty when there is none.
std::string findPicture(const std::string& threadId, long long since) {
    const gchar* variable = g_getenv("CODEX_HOME");
    std::string generated = agent::codexHomeFolder(variable ? variable : "", g_get_home_dir(), '/') + "/generated_images";
    std::vector<std::string> threads;
    if (agent::isSafeThreadId(threadId))
        threads.push_back(threadId);
    threads.push_back("");
    for (const std::string& thread : threads) {
        std::vector<agent::PictureEntry> entries = listPictures(generated, thread);
        int chosen = agent::choosePicture(thread, entries, since, true);
        if (chosen >= 0)
            return generated + "/" + entries[(size_t)chosen].folder + "/" + entries[(size_t)chosen].name;
    }
    return std::string();
}

//the last words of what the program said, from the start of a letter
std::string lastWords(const std::string& said, size_t limit) {
    size_t first = said.find_first_not_of(" \t\r\n"), last = said.find_last_not_of(" \t\r\n");
    if (first == std::string::npos)
        return std::string();
    std::string text = said.substr(first, last - first + 1);
    size_t start = text.size() > limit ? text.size() - limit : 0;
    while (start < text.size() && ((unsigned char)text[start] & 0xC0) == 0x80)
        start++;
    return text.substr(start);
}

void doPicture(const Run& run) {
    std::string model, effort;
    resolveModel(run, model, effort); //the model and level of the window, as for a text
    if (run.cancelled())
        return;
    vai::Error error;
    std::string picture, folder = makeWorkFolder();
    if (folder.empty()) {
        error = vai::Error(vai::ErrorCode::NoProgram, "không tạo được thư mục tạm");
    } else {
        std::string input = agent::imageStandardInput(run.prompt), spoken;
        long long since = g_get_real_time() / 1000;
        agent::OutputParser parser(agent::Output::CodexJson);
        Outcome outcome = execute(run, agent::imageArguments(*run.program, model, effort, folder), &input, folder, &parser, [&](const std::string& text) {
            if (spoken.size() < 64 * 1024)
                spoken += text;
        }, kTimeout, kMaxOutput);
        Storage::removeTree(folder);
        for (const std::string& text : parser.finish())
            spoken += text;
        error = errorOf(run, outcome, parser, model, effort);
        if (error.ok()) {
            picture = findPicture(parser.threadId(), since);
            if (picture.empty())
                error = vai::Error(vai::ErrorCode::NoPicture, vai::redact(lastWords(spoken, 260), ""));
        }
    }
    AIClient::Callbacks callbacks = run.callbacks;
    std::string message = run.say(error);
    run.tell([callbacks, picture, message]() { callbacks.picture(picture, message); });
}

//Runs the status command of the program, nothing else. A program that cannot be started, or that does not answer in time, is Unknown:
//never "signed out".
void doLogin(const Run& run) {
    agent::LoginStatus status;
    std::vector<std::string> args;
    if (agent::loginStatusArguments(*run.program, args)) {
        Outcome outcome = execute(run, args, NULL, "", NULL, nullptr, kLoginTimeout, 64 * 1024);
        if (outcome.problem.empty() && !outcome.timedOut)
            status = agent::loginStatusFromOutput(*run.program, outcome.output + "\n" + outcome.errorOutput, outcome.exitCode);
    }
    AIClient::Callbacks callbacks = run.callbacks;
    run.tell([callbacks, status]() { callbacks.login(status); });
}

} // namespace

namespace AIAgentRunner {

bool isRunnable(const std::string& path) {
    return !path.empty() && g_file_test(path.c_str(), G_FILE_TEST_IS_REGULAR) && g_file_test(path.c_str(), G_FILE_TEST_IS_EXECUTABLE);
}

std::string findProgram(const agent::Agent& program, const std::string& chosen) {
    if (isRunnable(chosen))
        return chosen;
    for (const std::string& directory : searchDirectories()) {
        if (isRunnable(directory + "/" + program.command))
            return directory + "/" + program.command;
    }
    return std::string();
}

std::vector<agent::Model> knownModels(const agent::Agent& program) {
    if (program.kind == agent::Kind::Claude)
        return agent::claudeModels();
    std::lock_guard<std::mutex> guard(g_lock);
    return g_models[(int)program.kind];
}

AIClient::Request start(Mode mode, const vai::Config& config, const std::string& prompt, const AIClient::Callbacks& callbacks, std::string& reason) {
    const agent::Agent* program = agent::find(config.provider.id);
    if (!program) {
        reason = "Dịch vụ này không phải là chương trình AI trên máy.";
        return AIClient::Request();
    }
    if (mode == Mode::Picture && !program->canMakeImages) {
        reason = program->displayName + " không tạo được ảnh. Chỉ Codex CLI làm được việc này.";
        return AIClient::Request();
    }
    if (!isRunnable(config.executable)) {
        reason = AIText::forError(vai::Error(vai::ErrorCode::NoProgram, "không còn ở chỗ đã tìm thấy"), config);
        return AIClient::Request();
    }
    if (!config.model.empty() && !agent::isPlausibleModelName(config.model)) {
        reason = AIText::forError(vai::Error(vai::ErrorCode::Model, "invalid name"), config);
        return AIClient::Request();
    }
    Run run;
    run.request = std::make_shared<std::atomic<bool> >(false);
    run.config = config;
    run.program = program;
    run.prompt = prompt;
    run.callbacks = callbacks;
    std::thread(mode == Mode::Text ? doText : mode == Mode::Models ? doModels : mode == Mode::Picture ? doPicture : doLogin, run).detach();
    return run.request;
}

} // namespace AIAgentRunner

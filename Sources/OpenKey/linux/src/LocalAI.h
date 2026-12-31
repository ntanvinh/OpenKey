//
//  LocalAI.h
//  VOpenKey AI, Linux
//
//  The AI that runs on this computer: what the computer can do, which model suits it, and one click from nothing to an assistant that answers:
//    1. Ollama, the program that runs models: the official file of its newest release on GitHub, unless there is one already;
//    2. its server, started as a child of this program and listening on this computer alone, unless one already runs;
//    3. the model, unless it is there; a download that was interrupted continues where it was;
//    4. a short question to the model, to know that it answers;
//    5. the settings of the assistant.
//  What is downloaded is a program that will be run. Linux has no signature of the maker to check, so: only https, only from the page of
//  Ollama on GitHub, and the SHA-256 GitHub publishes for the file must match, always. It is unpacked in a folder of its own and moved to
//  its place (~/.local/share/VOpenKey/ollama) only then. No password is asked and nothing of the system is touched.
//  The server of someone else (a service of the system, a terminal) is used as it is and never stopped.
//
#pragma once
#include <functional>
#include <set>
#include <string>
#include <vector>
#include "Http.h"
#include "Ui.h"

namespace LocalAI {

struct Hardware {
    std::string processor, graphics;        //graphics: the NVIDIA card, empty when there is none (the others are not used by Ollama's package)
    unsigned long long memory = 0, graphicsMemory = 0, freeDisk = 0;
    int cores = 1;
    double load = 0;                        //1: every core is busy
    bool onBattery = false, memoryIsFull = false;
};
Hardware thisComputer();
std::string summary(const Hardware& hardware);

struct Model {
    std::string tag, name, summary, vietnamese;
    unsigned long long bytes = 0;           //0: not known
    int quality = 0, speed = 0;
    bool custom = false;                    //named by the user
};
const std::vector<Model>& catalog();        //engine/ai/local-models.json, smallest first
/// The name without the spaces around it, empty when it cannot be the name of a model.
std::string validTag(const std::string& text);
/// Asks the library of Ollama; `problem` is empty when `bytes` is known. `missing`: there is no such model.
void lookUp(const std::string& tag, const std::function<void(unsigned long long bytes, bool missing, const std::string& problem)>& done);

enum class Fit { Smooth, Tight, TooBig };
struct Advice {
    Fit fit = Fit::Tight;
    std::string headline;
    std::vector<std::string> blockers, warnings;
    unsigned long long memoryNeeded = 0, diskNeeded = 0;
};
Advice advise(const Model& model, const Hardware& hardware, bool installed, bool downloaded);
const Model* recommended(const Hardware& hardware);
std::string formatBytes(unsigned long long bytes);

// --- the server -----------------------------------------------------------------------------------------------------------

std::string program();                      //the file of Ollama, empty when it is not on this computer
/// Whether the assistant is set to the server this program can start.
bool isOurAddress(const std::string& baseUrl);
/// Waits until a server answers, starting one when none does. Empty, or the reason. Never in the main thread.
std::string ensureServer(const Http::Cancel& cancel);

struct Status {
    bool installed = false, running = false, ours = false;
    std::string version;
    unsigned long long loaded = 0;          //bytes of the models in memory
    std::set<std::string> models;           //on this computer
};
void status(const std::function<void(const Status&)>& done);
void start(const std::function<void(const std::string& problem)>& done);
void stop();                                //only the one this program started; also when the program ends
void unload(const std::function<void(const std::string& problem)>& done);
void removeModel(const std::string& tag, const std::function<void(const std::string& problem)>& done);

// --- the installation -----------------------------------------------------------------------------------------------------

enum Step { InstallProgram, StartServer, DownloadModel, TryModel, UseModel, StepCount };
enum class State { Waiting, Running, Done, Failed };
struct Progress {
    bool running = false, succeeded = false, cancelled = false;
    Model model;
    struct { State state = State::Waiting; double fraction = -1; std::string detail; } steps[StepCount];
};
const Progress& progress();
void onProgress(const std::function<void()>& listener); //in the main loop, after each change
void install(const Model& model);
void cancel();                              //what was downloaded of a model is kept

} // namespace LocalAI

namespace LocalAIDialog {

void show();
/// The part of the AI settings about the server on this computer: how it is, and the buttons that start and stop it.
void addControls(GtkWidget* box);
void refreshControls();

} // namespace LocalAIDialog

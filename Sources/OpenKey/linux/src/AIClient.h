//
//  AIClient.h
//  VOpenKey AI, Linux
//
//  Asks an AI service for text and receives it as it is written, on a thread of its own; the answers come back in the main loop. What is
//  sent, how the answer is read and what the errors are is in the portable code (engine/AIProtocol.h). Care taken here:
//  - nothing is cached or stored: no cookies, no saved credentials;
//  - a redirect is never followed, so the key is never sent to another server than the one the user chose;
//  - the key goes only in a header, never in the address;
//  - the messages of errors have the key and anything that looks like one taken out.
//
#pragma once
#include <atomic>
#include <functional>
#include <memory>
#include <string>
#include <vector>
#include "../../engine/AIAgent.h"
#include "../../engine/AIProtocol.h"

namespace AIClient {

/// A request that runs. After cancel() nothing more is told.
typedef std::shared_ptr<std::atomic<bool> > Request;
void cancel(Request& request);

struct Callbacks {
    std::function<void(const std::string& piece)> text;
    std::function<void(const vai::Error& error, const std::string& message)> done;     //of a text; `message`: what to tell the user
    std::function<void(const std::vector<std::string>& names, const std::string& message)> models; //empty names: there was an error
    std::function<void(const std::string& path, const std::string& message)> picture;  //empty path: there was an error
    std::function<void(const vai::agent::LoginStatus& status)> login;
};

/// NULL and the reason when the request cannot be made.
Request generate(const vai::Config& config, const std::string& prompt, const Callbacks& callbacks, std::string& reason);
Request listModels(const vai::Config& config, const Callbacks& callbacks, std::string& reason);
/// Only Codex CLI makes pictures. `request` is the whole sentence said to it.
Request generateImage(const vai::Config& config, const std::string& request, const Callbacks& callbacks, std::string& reason);
/// The programs of the computer: whether they are signed in, as their own status command says.
Request checkLogin(const vai::Config& config, const Callbacks& callbacks, std::string& reason);

/// Runs `action` in the main loop unless the request was cancelled in the meantime.
void deliver(const Request& request, const std::function<void()>& action);

} // namespace AIClient

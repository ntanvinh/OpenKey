//
//  AIAgentRunner.h
//  VOpenKey AI, Linux
//
//  Runs an AI agent program (Codex CLI, Claude Code CLI, Antigravity CLI) for the assistant, in place of a request to a server: finds the
//  program, starts it for one request in a folder of its own that is empty, writes the request on its standard input and reads what it
//  prints as it comes. What each program is, what is passed to it and how its output is read is in the portable code (engine/AIAgent.h).
//  Care taken here: the program runs in a process group of its own, so that stopping a request takes down everything it started, and a
//  request ends after 10 minutes or 2 MB, whatever the program does.
//
#pragma once
#include <string>
#include <vector>
#include "AIClient.h"

namespace AIAgentRunner {

/// The file to run for an agent: `chosen` (what the user picked in the settings) when it can be run, otherwise the first one found in the
/// folders programs like these are usually installed in and those of PATH. Empty when there is none.
std::string findProgram(const vai::agent::Agent& agent, const std::string& chosen);
bool isRunnable(const std::string& path);
/// The models asked of the program so far (Claude Code has a fixed list); empty before the first answer.
std::vector<vai::agent::Model> knownModels(const vai::agent::Agent& agent);

enum class Mode { Text, Models, Picture, Login };
AIClient::Request start(Mode mode, const vai::Config& config, const std::string& prompt, const AIClient::Callbacks& callbacks, std::string& reason);

} // namespace AIAgentRunner

//
//  Mcp.h
//  VOpenKey AI, Linux
//
//  The MCP server: "vopenkey --mcp" speaks the Model Context Protocol on its standard input and output, so an AI program (Claude Code,
//  Codex...) can see how VOpenKey AI is set and change the safe settings. The tools have the names they have on macOS. It is a process of
//  its own, started by the AI program: it asks the VOpenKey AI that runs with "vopenkey --state" and "vopenkey --set", and never reads
//  what was typed, the snippets or an API key.
//
#pragma once
#include <string>

namespace Mcp {

int serve();

//in the program that runs
std::string state();                                                        //JSON
std::string setPreference(const std::string& name, const std::string& json); //empty, or what is wrong

} // namespace Mcp

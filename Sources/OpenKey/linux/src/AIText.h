//
//  AIText.h
//  VOpenKey AI, Linux
//
//  The sentences the user reads about the AI: what went wrong and what to do about it. The portable protocol code gives codes
//  and details; the words are here, in Vietnamese like the rest of the program.
//
#pragma once
#include <string>
#include "../../engine/AIProtocol.h"

namespace AIText {

std::string forAddressProblem(vai::AddressProblem problem);
std::string forKeyProblem(vai::KeyProblem problem);

/// The message of an error of a request, for the configuration that made it.
std::string forError(const vai::Error& error, const vai::Config& config);

/// A line under the name of a service in the settings, empty when there is nothing to add.
std::string noteForProvider(const std::string& providerId);

/// The name of a service as the menu shows it.
std::string displayName(const vai::Provider& provider);

} // namespace AIText

//
//  AIKeyStore.h
//  VOpenKey AI, Linux
//
//  The API keys of the AI services, in the keyring of the desktop (Secret Service: GNOME Keyring, KWallet...). A key is never written in the
//  settings, never in a log, and is given out only to make a request.
//
#pragma once
#include <string>

namespace AIKeyStore {

/// Looks which services have a key, without unlocking the keyring; App::changed() when it is known.
void refresh();
std::string keyForProvider(const std::string& providerId);
bool hasKeyForProvider(const std::string& providerId);
/// Saves the key; an empty key removes it. False when it could not be saved.
bool setKeyForProvider(const std::string& providerId, const std::string& key);

} // namespace AIKeyStore

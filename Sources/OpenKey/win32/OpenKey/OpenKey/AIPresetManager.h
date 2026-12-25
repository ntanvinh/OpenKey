//
//  AIPresetManager.h
//  VOpenKey AI, Windows
//
//  The conversions the user pinned in the tab "Yeu thich" of the AI window and the ones the user wrote (engine/AIUserPresets.h, kept in
//  %APPDATA%\VOpenKey\ai-presets-user.json), and the small window where they are written and ordered. Its list has what the tab shows, in
//  its order; ready-made conversions are in it when they are pinned (with the right button of the mouse in the AI window) and cannot be
//  edited. Changes are saved as they are made. Same as the sheet of the macOS app.
//
#pragma once
#include "stdafx.h"
#include "../../../engine/AIPresets.h"
#include "../../../engine/AIUserPresets.h"

namespace AIPresetManager {

/// The lists, read from the file the first time. A file that cannot be read is kept next to it under another name and the lists start empty.
vpreset::UserPresets& presets(const vpreset::Presets& system);
/// Writes the file. To be called after a change made outside the window.
bool save();

/// Opens the window over `owner`, which does not answer until it is closed; `closed` is called then.
void show(HWND owner, const vpreset::Presets& system, void (*closed)());
/// Closes the window when it is open.
void close();

} // namespace AIPresetManager

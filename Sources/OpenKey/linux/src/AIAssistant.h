//
//  AIAssistant.h
//  VOpenKey AI, Linux
//
//  The windows of the AI: the assistant, the conversions of the user and the settings.
//
#pragma once
#include <gtk/gtk.h>
#include <functional>
#include "../../engine/AIPresets.h"
#include "../../engine/AIUserPresets.h"

namespace AIAssistant {

void toggle();                           //the shortcut or the menu

} // namespace AIAssistant

namespace AIPresetManager {

/// What the user pinned or wrote, read from the file the first time.
vpreset::UserPresets& presets(const vpreset::Presets& system);
bool save();
/// The window that edits them, over `owner`; `closed` is called when it goes.
void show(GtkWidget* owner, const vpreset::Presets& system, const std::function<void()>& closed);

} // namespace AIPresetManager

namespace AISettingsDialog {

void show();

} // namespace AISettingsDialog

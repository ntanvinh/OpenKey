//
//  Panels.h
//  VOpenKey AI, Linux
//
//  The windows opened from the menu, the icon of the panel and what watches Caps Lock and new versions.
//
#pragma once
#include <gtk/gtk.h>

namespace Panels {

void showControlPanel();                //ControlPanel.cpp
void showFeatures();                    //Features.cpp
void showSuggestionOptions(GtkWidget* parent);
void showMacros();                      //Tools.cpp
void showConvert();
void quickConvert();
void showDonation();                    //About.cpp
void showAbout();

} // namespace Panels

namespace Tray {

void start();                           //the icon and its menu, and the notice of Caps Lock

} // namespace Tray

namespace Updater {

void start();                           //looks by itself, when the setting is on
void checkNow(GtkWidget* parent);

} // namespace Updater

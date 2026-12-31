//
//  CaseBar.h
//  VOpenKey AI, Linux
//
//  The list that changes the case of the selected text. It comes up by itself when text is selected, or by its shortcut.
//
#pragma once
#include <glib.h>
#include <functional>
#include <string>

namespace CaseBar {

void start();
void toggle();                          //the shortcut or the menu
/// The selected text, empty when there is none: what the program tells through IBus, else the selection of X11.
void withSelection(const std::function<void(const std::string&)>& done);
bool isVisible();
void hide();
void fieldLeft();
void fieldReset();                       //a click in the program, for one
bool clicked(int row);                   //in the panel of IBus (Wayland); false when the list is not there                       //the text field lost the keyboard
/// A key pressed in a text field; true when it was for the list. `modifiers` as in Shortcut.h.
bool keyDown(guint keyval, guint keycode, int modifiers);

} // namespace CaseBar

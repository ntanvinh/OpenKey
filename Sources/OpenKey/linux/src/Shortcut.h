//
//  Shortcut.h
//  VOpenKey AI, Linux
//
//  A shortcut is a number, as on Windows: the key in the low byte ('A', '1', 0x70 for F1...), then 0x100 Ctrl, 0x200 Alt, 0x400 Super,
//  0x800 Shift, 0x8000 beep. The key 0xFE stands for "modifiers only".
//
#pragma once
#include <gtk/gtk.h>
#include <functional>
#include <string>
#include <vector>

namespace Shortcut {

const int kNone = (int)0xFE0000FE;
const int kModifiersOnly = 0xFE;
enum { kControl = 0x100, kAlt = 0x200, kSuper = 0x400, kShift = 0x800, kBeep = 0x8000 };

struct Entry {
    int* shortcut;
    const char* setting;
    int fallback;
    const int* enabled;     //NULL: always
    int action;             //App::Action
    const char* name;       //"mở snippet", for the message about a conflict
    const char* title;      //the row in the settings
};
const std::vector<Entry>& entries();

bool isNone(int shortcut);
int keyOf(guint keyval, guint hardwareKeycode); //the low byte for a key, 0 when it cannot be one
int modifiersOf(guint state);
bool matches(int shortcut, int key, int modifiers);
std::string describe(int shortcut);
std::string conflictOf(int shortcut, const int* own);
void save(const Entry& entry, int value);

/// A button that shows a shortcut and records a new one when it is pressed. `message` gets what to tell the user.
GtkWidget* field(const Entry& entry, const std::function<void(const std::string&)>& message);
bool isRecording();

/// X11 only: the shortcuts also work where nothing is being typed (a picture viewer, the desktop...).
void grabGlobally();

} // namespace Shortcut

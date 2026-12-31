//
//  Typing.h
//  VOpenKey AI, Linux
//
//  The input method: an engine of IBus. Every key of a text field comes here, goes through the typing engine (engine/), and what comes out
//  is written into the field. Two ways of writing:
//    - straight into the text, taking letters back with "delete surrounding text": most programs;
//    - as an underlined word that is written when it is finished: programs that do not let the text be changed (terminals).
//
#pragma once
#include <functional>
#include <string>
#include <vector>

namespace Typing {

enum class Status {
    NoIBus,          //ibus-daemon does not run
    NotChosen,       //it runs, another input method is in use
    Ready
};

void start();
void stop();
Status status();
/// Puts VOpenKey AI in the input sources of the desktop and makes it the one in use.
void chooseAsInputMethod(const std::function<void(bool)>& done);
void giveBack(const std::function<void()>& done);                         //the user ends the program: IBus goes back to the plain keyboard, else it would start us again

std::string currentApp();                //"firefox", "org.gnome.gedit": lower case
bool hasField();                         //a text field has the keyboard
bool inOwnWindow();
bool fieldIsSecret();

void switchLanguage();                   //by the shortcut or the menu: remembered for the program in use
void languageChanged();                  //vLanguage was set by someone else
void resetWord();                        //the word being typed is over
bool restoreWord();

bool acceptSuggestion(int slot);
bool caretLine(int& x, int& y, int& height); //on the screen; false when the program does not tell

/// Wayland does not let a program put a window next to the text of another one: the suggestions are shown by the panel of IBus there.
/// False on X11, where the bar of VOpenKey AI is used.
bool showInPanel(const std::vector<std::string>& words);
/// The same for the list of the letter cases: one row under another, Alt+1, Alt+2... `chosen` is lit.
bool showListInPanel(const std::vector<std::string>& rows, int chosen);
void hideInPanel();

/// The selected text, when the program tells it through IBus.
std::string selectedText();
/// Writes `text` where the user is typing (a selection is replaced). False when no field has the keyboard.
bool insertText(const std::string& text);
/// Calls back when a field of another program gets the keyboard, or with false after `timeoutMs`.
void whenFieldReady(int timeoutMs, const std::function<void(bool)>& done);

} // namespace Typing

//
//  Ui.h
//  VOpenKey AI, Linux
//
//  Short names for the widgets the windows are made of. Colours and fonts come from the theme of the desktop, so every window follows a
//  light or a dark one; the few rules of our own are in Ui.cpp.
//
#pragma once
#include <gtk/gtk.h>
#include <functional>
#include <string>
#include <vector>

namespace Ui {

typedef std::function<void()> Action;

void start();                                                   //the style sheet
void on(GtkWidget* widget, const char* signal, const Action& action);
bool darkTheme();

GtkWidget* window(const std::string& title, int width, int height, bool resizable = true); //closing hides it, Esc closes it
void fill(GtkWidget* window, GtkWidget* page);                   //a page that scrolls when the screen is lower than it
void present(GtkWidget* window);

GtkWidget* column(int spacing = 8, int margin = 0);
GtkWidget* row(int spacing = 8);
GtkWidget* add(GtkWidget* box, GtkWidget* child, bool expand = false); //returns the child
GtkWidget* label(const std::string& text, const char* style = NULL, bool wrap = true);
GtkWidget* heading(const std::string& text);
GtkWidget* button(const std::string& text, const Action& action, const char* style = NULL);
GtkWidget* check(const std::string& text, int* variable, const char* setting, const Action& changed = Action());
GtkWidget* entry(const std::string& placeholder = std::string());
GtkWidget* combo(const std::vector<std::string>& items, int chosen);
void fillCombo(GtkWidget* combo, const std::vector<std::string>& items, int chosen);
GtkWidget* scrolled(GtkWidget* child, int minHeight = -1);
GtkWidget* textView(bool editable);                             //wraps words
void linkLabel(GtkWidget* label, GtkWidget* field);             //for screen readers and the mnemonic
void describe(GtkWidget* widget, const std::string& name);      //the accessible name

std::string textOf(GtkWidget* entryOrTextView);
void setText(GtkWidget* entryOrTextViewOrLabel, const std::string& text);
void clear(GtkWidget* container);
void setStyle(GtkWidget* widget, const char* style, bool on);
void setStatus(GtkWidget* label, const std::string& text, const char* style = NULL); //"error", "success", "warning" or NULL

void message(GtkWidget* parent, const std::string& title, const std::string& text, bool isError = false);
/// The button that changes something is never the default when `destructive`.
bool confirm(GtkWidget* parent, const std::string& title, const std::string& text, const std::string& yes, bool destructive);
std::string chooseFile(GtkWidget* parent, const std::string& title, bool save, const std::string& name = std::string(),
                       const std::string& patternName = std::string(), const std::string& pattern = std::string(), bool folder = false);

/// A small window above the others that never takes the keyboard from the program in front.
GtkWidget* popup(const std::string& title);
void showPopupBelow(GtkWidget* popup, int x, int y, int height); //the line of text it belongs to, screen coordinates
void showPopupAtPointer(GtkWidget* popup);
void toast(const std::string& text, int milliseconds = 3500);

std::string clipboardText();
void setClipboardText(const std::string& text);

std::string oneLine(const std::string& text, size_t maxCharacters);
std::string escaped(const std::string& text);                   //for markup

void after(int milliseconds, const Action& action);
void later(const Action& action);                               //from the main loop, any thread may ask

} // namespace Ui

namespace Front {

/// The window of the program the user was in, noted before one of ours takes the keyboard.
void remember();
/// Gives the keyboard back to it, then writes the text there; what cannot be written goes to the clipboard and the user is told.
void insertText(const std::string& text);

} // namespace Front

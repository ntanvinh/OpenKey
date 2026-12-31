//
//  Storage.h
//  VOpenKey AI, Linux
//
//  Files of the user (~/.local/share/VOpenKey), settings (~/.config/VOpenKey/settings.ini) and the data inside the program.
//
#pragma once
#include <string>
#include <vector>

namespace Storage {

std::string dataFolder();
std::string subFolder(const std::string& name);          //made when it is not there
std::string configFolder();
std::string readFile(const std::string& path);           //without a byte order mark, empty when it cannot be read
bool writeFile(const std::string& path, const std::string& content); //atomic, only the user can read it
bool exists(const std::string& path);
void removeTree(const std::string& path);
std::string resourceText(const std::string& name);       //data built into the program (data/vopenkey.gresource.xml)

} // namespace Storage

namespace Settings {

void load();
bool has(const std::string& key);
int getInt(const std::string& key, int fallback);
void setInt(const std::string& key, int value);
std::string getText(const std::string& key, const std::string& fallback = std::string());
void setText(const std::string& key, const std::string& value);
std::vector<unsigned char> getBytes(const std::string& key);
void setBytes(const std::string& key, const std::vector<unsigned char>& bytes);
void remove(const std::string& key);

} // namespace Settings

//a variable of the program and its setting have the same name
#define APP_GET_DATA(variable, fallback) variable = Settings::getInt(#variable, fallback)
#define APP_SET_DATA(variable, value) do { variable = (value); Settings::setInt(#variable, (int)variable); } while (0)

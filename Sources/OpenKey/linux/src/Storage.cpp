//
//  Storage.cpp
//  VOpenKey AI, Linux
//
#include "Storage.h"
#include <gio/gio.h>
#include <glib/gstdio.h>
#include <sys/stat.h>
#include <unistd.h>

namespace {

GKeyFile* g_settings = NULL;
const char kGroup[] = "VOpenKey";

std::string madeFolder(const std::string& path) {
    g_mkdir_with_parents(path.c_str(), 0700);
    return path;
}

std::string settingsFile() {
    return Storage::configFolder() + "/settings.ini";
}

void saveSettings() {
    gsize length = 0;
    gchar* text = g_key_file_to_data(g_settings, &length, NULL);
    if (!Storage::writeFile(settingsFile(), std::string(text, length)))
        g_warning("the settings could not be saved in %s", settingsFile().c_str());
    g_free(text);
}

} // namespace

namespace Storage {

std::string dataFolder() {
    return madeFolder(std::string(g_get_user_data_dir()) + "/VOpenKey");
}

std::string subFolder(const std::string& name) {
    return madeFolder(dataFolder() + "/" + name);
}

std::string configFolder() {
    return madeFolder(std::string(g_get_user_config_dir()) + "/VOpenKey");
}

std::string readFile(const std::string& path) {
    gchar* text = NULL;
    gsize length = 0;
    if (!g_file_get_contents(path.c_str(), &text, &length, NULL))
        return std::string();
    std::string content(text, length);
    g_free(text);
    if (content.compare(0, 3, "\xEF\xBB\xBF") == 0)
        content.erase(0, 3);
    return content;
}

bool writeFile(const std::string& path, const std::string& content) {
    gchar* folder = g_path_get_dirname(path.c_str());
    g_mkdir_with_parents(folder, 0700);
    g_free(folder);
    return g_file_set_contents_full(path.c_str(), content.data(), (gssize)content.size(),
                                    (GFileSetContentsFlags)(G_FILE_SET_CONTENTS_CONSISTENT | G_FILE_SET_CONTENTS_DURABLE), 0600, NULL);
}

bool exists(const std::string& path) {
    return g_file_test(path.c_str(), G_FILE_TEST_EXISTS);
}

void removeTree(const std::string& path) {
    //a link is removed, what it points to is not touched
    if (!g_file_test(path.c_str(), G_FILE_TEST_IS_SYMLINK) && g_file_test(path.c_str(), G_FILE_TEST_IS_DIR)) {
        GDir* folder = g_dir_open(path.c_str(), 0, NULL);
        if (folder) {
            while (const gchar* name = g_dir_read_name(folder))
                removeTree(path + "/" + name);
            g_dir_close(folder);
        }
    }
    g_remove(path.c_str());
}

std::string resourceText(const std::string& name) {
    GBytes* bytes = g_resources_lookup_data(("/vn/io/lssoft/vopenkey/" + name).c_str(), G_RESOURCE_LOOKUP_FLAGS_NONE, NULL);
    if (!bytes)
        return std::string();
    gsize size = 0;
    const char* data = (const char*)g_bytes_get_data(bytes, &size);
    std::string text(data, size);
    g_bytes_unref(bytes);
    return text;
}

} // namespace Storage

namespace Settings {

void load() {
    if (g_settings)
        return;
    g_settings = g_key_file_new();
    std::string file = settingsFile();
    if (Storage::exists(file) && !g_key_file_load_from_file(g_settings, file.c_str(), G_KEY_FILE_NONE, NULL))
        g_rename(file.c_str(), (file + ".unreadable").c_str()); //kept where the user can find it
}

bool has(const std::string& key) {
    return g_key_file_has_key(g_settings, kGroup, key.c_str(), NULL);
}

int getInt(const std::string& key, int fallback) {
    GError* error = NULL;
    int value = g_key_file_get_integer(g_settings, kGroup, key.c_str(), &error);
    if (error) {
        g_error_free(error);
        return fallback;
    }
    return value;
}

void setInt(const std::string& key, int value) {
    if (has(key) && getInt(key, ~value) == value)
        return;
    g_key_file_set_integer(g_settings, kGroup, key.c_str(), value);
    saveSettings();
}

std::string getText(const std::string& key, const std::string& fallback) {
    gchar* text = g_key_file_get_string(g_settings, kGroup, key.c_str(), NULL);
    if (!text)
        return fallback;
    std::string value(text);
    g_free(text);
    return value;
}

void setText(const std::string& key, const std::string& value) {
    if (has(key) && getText(key) == value)
        return;
    g_key_file_set_string(g_settings, kGroup, key.c_str(), value.c_str());
    saveSettings();
}

std::vector<unsigned char> getBytes(const std::string& key) {
    gsize size = 0;
    std::string text = getText(key);
    if (text.empty())
        return std::vector<unsigned char>();
    guchar* bytes = g_base64_decode(text.c_str(), &size);
    std::vector<unsigned char> result(bytes, bytes + size);
    g_free(bytes);
    return result;
}

void setBytes(const std::string& key, const std::vector<unsigned char>& bytes) {
    gchar* text = g_base64_encode(bytes.data(), bytes.size());
    setText(key, text);
    g_free(text);
}

void remove(const std::string& key) {
    if (!has(key))
        return;
    g_key_file_remove_key(g_settings, kGroup, key.c_str(), NULL);
    saveSettings();
}

} // namespace Settings

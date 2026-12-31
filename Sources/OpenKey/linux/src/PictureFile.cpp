//
//  PictureFile.cpp
//  VOpenKey AI, Linux
//
#include "PictureFile.h"
#include "App.h"
#include "../../engine/AIPresets.h"
#include <gio/gio.h>
#include <glib/gstdio.h>

namespace {

const int kMaxSide = 16384;
const long long kMaxPixels = 100LL * 1000 * 1000;

std::string fittedFolder() {
    return std::string(g_get_user_cache_dir()) + "/VOpenKey/pictures/";
}

std::string timeStamp() {
    GDateTime* now = g_date_time_new_now_local();
    gchar* text = g_date_time_format(now, "%Y%m%d-%H%M%S");
    std::string stamp = text;
    g_free(text);
    g_date_time_unref(now);
    return stamp;
}

} // namespace

namespace PictureFile {

GdkPixbuf* load(const std::string& path) {
    int width = 0, height = 0;
    if (!gdk_pixbuf_get_file_info(path.c_str(), &width, &height) || width <= 0 || height <= 0 || width > kMaxSide || height > kMaxSide ||
        (long long)width * height > kMaxPixels)
        return NULL;
    return gdk_pixbuf_new_from_file(path.c_str(), NULL);
}

std::string fitToSize(const std::string& path, int width, int height) {
    if (width <= 0 || height <= 0 || width > 8192 || height > 8192)
        return std::string();
    GdkPixbuf* picture = load(path);
    if (!picture)
        return std::string();
    std::string result;
    int x = 0, y = 0, w = 0, h = 0;
    if (vpreset::coverCrop(gdk_pixbuf_get_width(picture), gdk_pixbuf_get_height(picture), width, height, x, y, w, h)) {
        GdkPixbuf* part = gdk_pixbuf_new_subpixbuf(picture, x, y, w, h);
        GdkPixbuf* fitted = gdk_pixbuf_scale_simple(part, width, height, GDK_INTERP_BILINEAR);
        static unsigned counter = 0;
        std::string file = fittedFolder() + "vopenkey-" + timeStamp() + "-" + std::to_string(++counter) + "-" + std::to_string(width) + "x" +
                           std::to_string(height) + ".png";
        g_mkdir_with_parents(fittedFolder().c_str(), 0700);
        if (fitted && gdk_pixbuf_save(fitted, file.c_str(), "png", NULL, NULL))
            result = file;
        if (fitted)
            g_object_unref(fitted);
        g_object_unref(part);
    }
    g_object_unref(picture);
    return result;
}

void deleteFitted(const std::string& path) {
    if (!path.empty() && path.compare(0, fittedFolder().size(), fittedFolder()) == 0)
        g_unlink(path.c_str());
}

std::string saveCopy(const std::string& path) {
    const gchar* downloads = g_get_user_special_dir(G_USER_DIRECTORY_DOWNLOAD);
    std::string folder = downloads ? downloads : g_get_home_dir();
    size_t dot = path.find_last_of('.');
    std::string extension = dot == std::string::npos ? ".png" : path.substr(dot);
    std::string base = folder + "/VOpenKey-" + timeStamp();
    GFile* from = g_file_new_for_path(path.c_str());
    std::string saved;
    for (int number = 1; number <= 20 && saved.empty(); number++) {
        std::string target = base + (number > 1 ? "-" + std::to_string(number) : "") + extension;
        GFile* to = g_file_new_for_path(target.c_str());
        GError* error = NULL;
        if (g_file_copy(from, to, G_FILE_COPY_NONE, NULL, NULL, NULL, &error))
            saved = target;
        bool again = error && g_error_matches(error, G_IO_ERROR, G_IO_ERROR_EXISTS);
        g_clear_error(&error);
        g_object_unref(to);
        if (!again)
            break;
    }
    g_object_unref(from);
    return saved;
}

void showInFolder(const std::string& path) {
    gchar* uri = g_filename_to_uri(path.c_str(), NULL, NULL);
    const gchar* uris[] = {uri, NULL};
    GDBusConnection* bus = g_bus_get_sync(G_BUS_TYPE_SESSION, NULL, NULL);
    std::string* folder = new std::string(path.substr(0, path.find_last_of('/')));
    if (bus) {
        g_dbus_connection_call(bus, "org.freedesktop.FileManager1", "/org/freedesktop/FileManager1", "org.freedesktop.FileManager1", "ShowItems",
                               g_variant_new("(^ass)", uris, ""), NULL, G_DBUS_CALL_FLAGS_NONE, 5000, NULL, [](GObject* bus, GAsyncResult* result, gpointer data) {
            GVariant* answer = g_dbus_connection_call_finish(G_DBUS_CONNECTION(bus), result, NULL);
            if (answer)
                g_variant_unref(answer);
            else
                App::openUri(*(std::string*)data); //a desktop without a file manager that can point at a file
            delete (std::string*)data;
        }, folder);
        g_object_unref(bus);
    } else {
        delete folder;
    }
    g_free(uri);
}

} // namespace PictureFile

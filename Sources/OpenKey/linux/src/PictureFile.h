//
//  PictureFile.h
//  VOpenKey AI, Linux
//
//  The picture an AI made: read with limits, cut to a size, saved and shown.
//
#pragma once
#include <gdk-pixbuf/gdk-pixbuf.h>
#include <string>

namespace PictureFile {

/// NULL when it is not a picture or is too large. The caller frees it.
GdkPixbuf* load(const std::string& path);
/// A copy cut to exactly width x height pixels, a file of ours; empty when it cannot be made.
std::string fitToSize(const std::string& path, int width, int height);
void deleteFitted(const std::string& path);      //only a file fitToSize made
/// A copy in the folder of the downloads, with a name of its own. The path, or empty.
std::string saveCopy(const std::string& path);
void showInFolder(const std::string& path);

} // namespace PictureFile

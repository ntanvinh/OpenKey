//
//  Snippets.h
//  VOpenKey AI, Linux
//
#pragma once
#include <string>
#include "../../engine/SnippetStore.h"

namespace Snippets {

vsnippet::Store& store();
void changed();                         //saves a moment later
void flush();

void showPalette();
void showEditor();

} // namespace Snippets

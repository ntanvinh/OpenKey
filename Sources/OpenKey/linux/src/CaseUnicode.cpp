//
//  CaseUnicode.cpp
//  VOpenKey AI, Linux
//
#include "CaseUnicode.h"
#include <glib.h>

namespace {

class GlibUnicode : public vcase::Unicode {
public:
    std::u16string toUpper(const std::u16string& text) const override { return changed(text, [](const char* t) { return g_utf8_strup(t, -1); }); }
    std::u16string toLower(const std::u16string& text) const override { return changed(text, [](const char* t) { return g_utf8_strdown(t, -1); }); }
    std::u16string decompose(const std::u16string& text) const override { return changed(text, [](const char* t) { return g_utf8_normalize(t, -1, G_NORMALIZE_NFD); }); }
    std::u16string compose(const std::u16string& text) const override { return changed(text, [](const char* t) { return g_utf8_normalize(t, -1, G_NORMALIZE_NFC); }); }

    vcase::Kind kindOf(char32_t c) const override {
        if (g_unichar_isdigit(c))
            return vcase::Kind::Digit;
        if (g_unichar_isupper(c) || g_unichar_istitle(c))
            return vcase::Kind::Upper;
        if (g_unichar_islower(c))
            return vcase::Kind::Lower;
        return g_unichar_isalpha(c) || g_unichar_ismark(c) ? vcase::Kind::Other : vcase::Kind::Separator;
    }

    bool isMark(char32_t c) const override { return g_unichar_ismark(c); }

private:
    template <typename Change>
    std::u16string changed(const std::u16string& text, Change change) const {
        gchar* result = change(vcase::toUtf8(text).c_str());
        if (!result)
            return text;
        std::u16string out = vcase::toUtf16(result);
        g_free(result);
        return out;
    }
};

} // namespace

namespace CaseUnicode {

const vcase::Unicode& unicode() {
    static const GlibUnicode one;
    return one;
}

} // namespace CaseUnicode

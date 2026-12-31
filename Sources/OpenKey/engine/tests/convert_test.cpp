// Tests of the code table converter (ConvertTool.h): what it does to the case of letters, with and without tone marks, and to the last
// letter of a text.
//
//   clang++ -std=c++11 -I.. convert_test.cpp ../Engine.cpp ../Vietnamese.cpp ../Macro.cpp ../SmartSwitchKey.cpp \
//       ../ConvertTool.cpp -o /tmp/convert_test && /tmp/convert_test
//
// The expected texts hold Vietnamese letters, so this file is UTF-8 (MSVC needs /utf-8).
#include "Engine.h"
#include "ConvertTool.h"
#include <cstdio>
#include <string>

//what the engine wants the application to define
int vLanguage = 1;
int vInputType = 0;       //Telex
int vFreeMark = 0;
int vCodeTable = 0;       //Unicode
int vSwitchKeyStatus = 0;
int vCheckSpelling = 0;
int vUseModernOrthography = 0;
int vQuickTelex = 0;
int vRestoreIfWrongSpelling = 0;
int vFixRecommendBrowser = 0;
int vUseMacro = 0;
int vUseMacroInEnglishMode = 0;
int vAutoCapsMacro = 0;
int vUseSmartSwitchKey = 0;
int vUpperCaseFirstChar = 0;
int vTempOffSpelling = 0;
int vAllowConsonantZFWJ = 0;
int vQuickStartConsonant = 0;
int vQuickEndConsonant = 0;
int vRememberCode = 0;
int vOtherLanguage = 0;
int vTempOffOpenKey = 0;

static int failures = 0;

static std::string converted(const std::string& text, int from, int to) {
    convertToolFromCode = (Uint8)from;
    convertToolToCode = (Uint8)to;
    return convertUtil(text);
}

static void check(int line, const std::string& got, const std::string& want) {
    if (got != want) {
        printf("FAIL line %d: got \"%s\", want \"%s\"\n", line, got.c_str(), want.c_str());
        failures++;
    }
}
#define CHECK_TEXT(got, want) check(__LINE__, got, want)

static void options(bool caps, bool small, bool firstLetter, bool eachWord, bool removeMark) {
    convertToolToAllCaps = caps;
    convertToolToAllNonCaps = small;
    convertToolToCapsFirstLetter = firstLetter;
    convertToolToCapsEachWord = eachWord;
    convertToolRemoveMark = removeMark;
}

int main() {
    const std::string text = "Đường Ấn TIẾNG Việt, ABC xyz. Ồ";

    //nothing chosen: only the table changes, every letter keeps its case
    options(false, false, false, false, false);
    CHECK_TEXT(converted(text, 0, 0), text);
    for (int table = 2; table <= 4; table++) //there and back
        CHECK_TEXT(converted(converted(text, 0, table), table, 0), text);
    //TCVN3 has one code for "Á" and "á": the other letters of the word tell
    CHECK_TEXT(converted(converted("Đường TIẾNG Việt ỨNG, Vá má", 0, 1), 1, 0), "Đường TIẾNG Việt ỨNG, Vá má");
    for (int table = 1; table <= 4; table++) { //the last letter is written like any other
        std::string followed = converted("cấ ", 0, table);
        CHECK_TEXT(converted("cấ", 0, table) + " ", followed);
    }

    options(false, false, false, false, true);
    CHECK_TEXT(converted(text, 0, 0), "Duong An TIENG Viet, ABC xyz. O");

    //a choice about the case is still followed
    options(true, false, false, false, false);
    CHECK_TEXT(converted("Đường ấn abc", 0, 0), "ĐƯỜNG ẤN ABC");
    options(false, true, false, false, false);
    CHECK_TEXT(converted(text, 0, 0), "đường ấn tiếng việt, abc xyz. ồ");
    options(false, false, true, false, false);
    CHECK_TEXT(converted("đường ẤN. ồ ABC", 0, 0), "Đường ấn. Ồ abc");
    options(false, false, false, true, false);
    CHECK_TEXT(converted("đường ẤN tiếng", 0, 0), "Đường Ấn Tiếng");
    options(true, false, false, false, true);
    CHECK_TEXT(converted("đường Ấn", 0, 0), "DUONG AN");
    options(false, true, false, false, true);
    CHECK_TEXT(converted("Đường Ấn", 0, 0), "duong an");
    options(false, false, false, true, true);
    CHECK_TEXT(converted("đường ấn", 0, 0), "Duong An");

    printf(failures ? "%d FAILED\n" : "ALL OK\n", failures);
    return failures ? 1 : 0;
}

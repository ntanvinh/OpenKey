// Tests of the pinned conversions and of those the user writes (portable C++): what is read from the file and what is dropped, the order of the
// tab "Yeu thich", the limits, and that a conversion that is deleted is no longer pinned.
//
//   clang++ -std=c++11 -I.. ai_user_presets_test.cpp ../AIUserPresets.cpp ../AIPresets.cpp ../MiniJson.cpp -o /tmp/t && /tmp/t
#include "AIPresets.h"
#include "AIUserPresets.h"
#include <cstdio>

using namespace vpreset;

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while (0)

static UserPreset make(const std::string& id, const std::string& title, const std::string& instruction) {
    UserPreset p;
    p.id = id; p.title = title; p.summary = "about " + title; p.instruction = instruction;
    return p;
}

static std::string joined(const std::vector<std::string>& ids) {
    std::string all;
    for (size_t i = 0; i < ids.size(); i++)
        all += (i ? "," : "") + ids[i];
    return all;
}

int main() {
    std::vector<std::string> system;
    system.push_back("fix"); system.push_back("short"); system.push_back("polite");

    // no file, or a file that is not what this program wrote: nothing pinned, nothing own, and it can be used
    UserPresets u;
    const char* broken[] = {"", "{\"pinnedIds\": [\"fix\"", "[]", "\"x\""};
    for (size_t i = 0; i < 4; i++) {
        CHECK(!u.load(broken[i], system));
        CHECK(u.pinnedIds().empty() && u.custom().empty() && u.favorites().empty());
    }
    CHECK(u.pin("fix") && u.isPinned("fix"));
    CHECK(u.load("{}", system) && u.favorites().empty());
    CHECK(u.load("{\"pinnedIds\": 3, \"customPresets\": \"x\"}", system) && u.favorites().empty());   // lists of a wrong kind

    // adding, pinning and the order of the tab: the pinned ones first, then the user's own that are not pinned
    CHECK(u.add(make("user.1", "Nhat", "Dich sang tieng Nhat.")) && u.add(make("user.2", "Commit", "Viet commit message.")));
    CHECK(!u.add(make("user.1", "again", "x")) && !u.add(make("fix", "takes a ready-made id", "x")) && !u.add(make("", "no id", "x")));
    CHECK(u.custom().size() == 2);
    CHECK(u.pin("short") && u.pin("user.2") && u.pin("fix"));
    CHECK(!u.pin("fix") && !u.pin("nobody") && !u.pin(""));                              // already pinned, unknown
    CHECK(joined(u.favorites()) == "short,user.2,fix,user.1");
    CHECK(u.movePinned("fix", -1) && joined(u.pinnedIds()) == "short,fix,user.2");
    CHECK(u.movePinned("short", 1) && joined(u.pinnedIds()) == "fix,short,user.2");
    CHECK(!u.movePinned("fix", -1) && !u.movePinned("user.2", 1) && !u.movePinned("user.1", 1) && !u.movePinned("fix", 0));
    CHECK(u.movePinned(u.pinnedIds()[2], -2) && joined(u.pinnedIds()) == "user.2,fix,short" && u.movePinned("user.2", 2));
    CHECK(joined(u.pinnedIds()) == "fix,short,user.2");

    // written and read back: the same, with accents, quotes and line breaks
    CHECK(u.update(make("user.1", "Ti\xE1\xBA\xBFng Nh\xE1\xBA\xADt \"\xE6\x97\xA5\"", "Line 1\nLine 2 \\ {text}")));
    CHECK(!u.update(make("user.9", "x", "y")) && !u.update(make("fix", "x", "y")));
    UserPresets again;
    CHECK(again.load(u.serialize(), system));
    CHECK(joined(again.favorites()) == joined(u.favorites()) && again.serialize() == u.serialize());
    CHECK(again.find("user.1") != NULL && again.find("user.1")->instruction == "Line 1\nLine 2 \\ {text}" && again.find("fix") == NULL);
    CHECK(again.find("user.1")->title == u.find("user.1")->title && again.find("user.1")->summary == u.find("user.1")->summary);

    // deleting one that is pinned unpins it; a ready-made one cannot be deleted
    CHECK(u.remove("user.2") && joined(u.pinnedIds()) == "fix,short" && joined(u.favorites()) == "fix,short,user.1");
    // the id may be the very string of the list that is being changed
    CHECK(u.pin("user.1") && u.remove(u.pinnedIds()[2]) && joined(u.favorites()) == "fix,short" && u.custom().empty());
    CHECK(!u.remove("fix") && !u.remove("user.2") && u.isPinned("fix"));
    CHECK(u.unpin(u.pinnedIds()[0]) && !u.unpin("fix") && joined(u.favorites()) == "short");

    // a file edited by hand, or of another version: what cannot be used is dropped, the rest stays
    CHECK(u.load("{\"pinnedIds\": [\"gone\", \"fix\", \"fix\", 7, \"user.a\", \"user.gone\"], \"customPresets\": ["
                 "{\"id\":\"user.a\",\"title\":\"A\\nB\",\"instruction\":\"do\"}, {\"title\":\"no id\",\"instruction\":\"x\"}, 5,"
                 "{\"id\":\"user.a\",\"title\":\"twice\",\"instruction\":\"x\"}, {\"id\":\"polite\",\"title\":\"takes it\",\"instruction\":\"x\"}]}", system));
    CHECK(joined(u.favorites()) == "fix,user.a" && u.custom().size() == 1);
    CHECK(u.find("user.a")->title == "A B" && u.find("user.a")->summary.empty());        // a title is one line

    // a button needs a title and an instruction
    CHECK(make("user.1", "T", "I").usable() && !make("user.1", " \t", "I").usable() && !make("user.1", "T", "\n ").usable());

    // the limits, also for what is in the file
    UserPresets full;
    full.load("", system);
    for (int i = 0; i < 60; i++)
        full.add(make("user." + std::to_string(i), "T", "I"));
    CHECK(full.custom().size() == UserPresets::kMaxCustom && !full.canAddMore());
    for (int i = 0; i < 20; i++)
        full.pin("user." + std::to_string(i));
    CHECK(full.pinnedIds().size() == UserPresets::kMaxPinned && !full.canPinMore() && !full.pin("fix"));
    CHECK(full.unpin("user.3") && full.pin("fix") && full.pinnedIds().back() == "fix");

    // the request of a conversion of the user has the same frame as that of a ready-made one
    Presets p;
    CHECK(parse("{\"promptTemplate\": \"{instruction} | only the text | {text}\", \"presets\": [{\"id\":\"a\",\"title\":\"A\",\"instruction\":\"x\"}]}", p));
    Preset own = Preset();
    own.instruction = "Dich {text}";
    CHECK(buildPrompt(p, own, " xin chao\n") == "Dich {text} | only the text | xin chao");

    printf(failures ? "%d FAILURES\n" : "ALL OK\n", failures);
    return failures ? 1 : 0;
}

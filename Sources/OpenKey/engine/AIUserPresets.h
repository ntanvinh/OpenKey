//
//  AIUserPresets.h
//  VOpenKey
//
//  What the user adds to the ready-made conversions of the AI window (AIPresets): the ones that are pinned in the tab "Yeu thich", and the
//  ones the user wrote. No platform code: the platform reads and writes the file (ai-presets-user.json, in the data folder of the program)
//  and gives its text here. Plain C++11, UTF-8, ASCII source. The file is JSON:
//
//      { "version": 1, "pinnedIds": ["fix", "user.<uuid>"], "customPresets": [ {"id", "title", "summary", "instruction"}, ... ] }
//
//  The ready-made conversions are never in this file, so nothing in it can break them: a file that cannot be read only means that there
//  are no pinned and no own conversions.
//
#ifndef AIUserPresets_h
#define AIUserPresets_h

#include <set>
#include <string>
#include <vector>

namespace vpreset {

struct UserPreset {
    std::string id;           //"user.<uuid>", never changes
    std::string title;        //one line
    std::string summary;      //one line, may be empty
    std::string instruction;  //what the AI is told to do with the text

    /// It can be a button: it has a title and an instruction. One that is still being written has not.
    bool usable() const;
};

class UserPresets {
public:
    static const size_t kMaxPinned = 10;
    static const size_t kMaxCustom = 50;

    /// Reads the file. `systemIds` are the ids of the ready-made conversions: a pin of an id that nobody has is dropped, and so is a
    /// conversion of the user that takes such an id, has no id, or repeats one. False (and the lists empty) when the text is not a JSON
    /// object: the platform keeps a copy of the file before it writes a new one.
    bool load(const std::string& fileText, const std::vector<std::string>& systemIds);
    std::string serialize() const;

    const std::vector<std::string>& pinnedIds() const { return pinned_; }
    const std::vector<UserPreset>& custom() const { return custom_; }
    /// NULL when the user has none with this id (also for a ready-made one).
    const UserPreset* find(const std::string& id) const;

    /// What the tab "Yeu thich" has, in order: the pinned ones as the user ordered them, then the user's own that are not pinned.
    std::vector<std::string> favorites() const;

    bool isPinned(const std::string& id) const;
    bool canPinMore() const { return pinned_.size() < kMaxPinned; }
    bool canAddMore() const { return custom_.size() < kMaxCustom; }

    /// Each says whether something changed.
    bool pin(const std::string& id);
    bool unpin(const std::string& id);
    /// Moves a pinned one by `delta` places (-1 is towards the first). False at the ends.
    bool movePinned(const std::string& id, int delta);
    /// `id` must be new ("user.<uuid>").
    bool add(const UserPreset& preset);
    /// Replaces the words of the one that has the id of `preset`.
    bool update(const UserPreset& preset);
    /// Also unpins it.
    bool remove(const std::string& id);

private:
    std::set<std::string> system_;
    std::vector<std::string> pinned_;
    std::vector<UserPreset> custom_;
};

} // namespace vpreset

#endif /* AIUserPresets_h */

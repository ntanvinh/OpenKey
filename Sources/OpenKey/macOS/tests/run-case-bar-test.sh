#!/bin/zsh
# Builds the case bar (CaseTransform, CaseBarPanel, CaseBar) and runs case_transform_test.m (the Unicode rules),
# case_bar_colors_test.m (contrast of the text on any backdrop, no window) and case_bar_test.m (when the list shows, which keys it
# takes, what it pastes; the real panel, moved off screen at once).
#
#   Sources/OpenKey/macOS/tests/run-case-bar-test.sh [directory for pictures of the panel]
#
# Nothing is typed or pressed and no application is asked anything: the application, Accessibility and the paste are stand-ins.
set -e
HERE=${0:A:h}
MAC=${HERE:h}/ModernKey
ENGINE=${HERE:h:h}/engine
WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT
cd "$WORK"

clang -fobjc-arc -Wall -g -I"$MAC" -framework Foundation "$MAC/CaseTransform.m" "$HERE/case_transform_test.m" -o case_transform_test
./case_transform_test

clang++ -std=c++17 -fobjc-arc -Wall -g -I"$MAC" -I"$ENGINE" -c "$MAC/SnippetInserter.mm" -o SnippetInserter.o
clang++ -std=c++17 -fobjc-arc -Wall -g -I"$MAC" -I"$ENGINE" -c "$MAC/DictionaryService.mm" -o DictionaryService.o
clang++ -std=c++17 -fobjc-arc -Wall -g -I"$MAC" -I"$ENGINE" -c "$MAC/WordSpeaker.mm" -o WordSpeaker.o
for f in SnippetSearch Suggest DictCatalog DictInflate DictStore MiniJson WordSpeech; do
    clang++ -std=c++17 -g -Wno-deprecated-declarations -I"$ENGINE" -c "$ENGINE/$f.cpp" -o $f.o
done
for f in CaseTransform CaseBarPanel DictionaryPalette AISelection CaretLocator SuggestionPanel VOKUI; do
    clang -fobjc-arc -Wall -g -I"$MAC" -c "$MAC/$f.m" -o $f.o
done
# the case bar does not show by itself while secure input is on, and the real answer is the state of this Mac (a locked screen: loginwindow
# holds it): the test gives its own answer through FakeSecureInput(). The same for "another application came to the front": the test
# posts kTestActivation itself, so whoever uses this Mac while it runs cannot put the list away in the middle of a check
clang -fobjc-arc -Wall -g -DIsSecureEventInputEnabled=FakeSecureInput -DNSWorkspaceDidActivateApplicationNotification=kTestActivation \
    -I"$MAC" -c "$MAC/CaseBar.m" -o CaseBar.o
# can the list be read on any backdrop? contrast of the name, the key and the preview, no window
clang -fobjc-arc -Wall -g -I"$MAC" -c "$HERE/case_bar_colors_test.m" -o case_bar_colors_test.o
clang -framework Cocoa -framework QuartzCore CaseBarPanel.o SuggestionPanel.o VOKUI.o case_bar_colors_test.o -o case_bar_colors_test
./case_bar_colors_test "${1:+$1/colors}"

clang -fobjc-arc -Wall -g -I"$MAC" -c "$HERE/case_bar_test.m" -o case_bar_test.o
clang++ -framework Cocoa -framework QuartzCore -framework Carbon -framework ApplicationServices -framework AVFoundation SnippetInserter.o DictionaryService.o \
    SnippetSearch.o Suggest.o DictCatalog.o DictInflate.o DictStore.o MiniJson.o WordSpeaker.o WordSpeech.o \
    CaseTransform.o CaseBarPanel.o CaseBar.o DictionaryPalette.o AISelection.o CaretLocator.o SuggestionPanel.o VOKUI.o case_bar_test.o -o case_bar_test
nohup ./case_bar_test "${1:-}" > output.txt 2>&1 &
TEST=$!
for i in {1..240}; do
    kill -0 $TEST 2>/dev/null || break
    grep -qE "ALL OK|FAILURES" output.txt && break
    sleep 0.5
done
cat output.txt
grep -q "ALL OK" output.txt

#!/bin/bash
# Build, sign and package VOpenKey AI for release, and with a version argument do the whole release in one go.
#
#   scripts/release.sh patch           raise the version (3.0.0 -> 3.0.1; minor, major or an explicit 3.1.0 also work), build,
#                                      sign, notarize, push, publish the GitHub release with the dmg, wait for the Windows
#                                      build that GitHub Actions attaches to it, and only then announce the new version in
#                                      version.json (read by the Windows app and by Mac apps older than the self-updating one).
#                                      The Mac app finds the release by itself, from GitHub, as soon as it is online and downloads
#                                      VOpenKey-<version>.dmg. The release also carries VOpenKey.dmg, the same file without the
#                                      version in its name, for the fixed link of the website. "current" releases the version
#                                      that is in the project without raising it.
#   scripts/release.sh patch --yes     the same without asking for confirmation
#   scripts/release.sh patch --dry-run check everything and say what would happen, change nothing
#
#   scripts/release.sh                 no version argument: only build, sign, make dist/VOpenKey-<version>.dmg (+ .sha256)
#   scripts/release.sh --notarize      also have Apple notarize it and staple the ticket (what other Macs need to open it
#                                      without a warning)
#   scripts/release.sh --publish       also create the GitHub release with the dmg; this puts it online, so it needs
#                                      --notarize as well (ALLOW_UNNOTARIZED=1 to publish anyway)
#   scripts/release.sh --announce      only write the current version to version.json, commit and push it (the last step of
#                                      a release, for when the Windows build had to be repaired by hand)
#
#   --no-windows                       do not wait for, and do not announce, the Windows build
#   --no-linux                         do not wait for the Linux package
#
# Signing uses the first "Developer ID Application" certificate in the keychain (SIGN_IDENTITY to pick another).
#
# Notarizing needs your Apple ID credentials in the keychain, once:
#   xcrun notarytool store-credentials VOpenKey-notary --apple-id <your apple id> --team-id <team id> --password <app-specific password>
# (app-specific password: appleid.apple.com > Sign-In and Security). NOTARY_PROFILE changes the profile name.
#
# The Windows zip is built by .github/workflows/release-windows.yml when the release is published, and the Linux package by release-linux.yml,
# see RELEASING.md.
source "$(dirname "$0")/common.sh"
source "$(dirname "$0")/release-notes.sh"

BUMP=""; NOTARIZE=0; PUBLISH=0; WINDOWS=1; LINUX=1; ASSUME_YES=0; DRY_RUN=0; ANNOUNCE_ONLY=0
for arg in "$@"; do
    case "$arg" in
        patch|minor|major|current) BUMP="$arg" ;;
        [0-9]*.[0-9]*.[0-9]*)      BUMP="$arg" ;;
        --notarize)  NOTARIZE=1 ;;
        --publish)   PUBLISH=1 ;;
        --no-windows) WINDOWS=0 ;;
        --no-linux)  LINUX=0 ;;
        --yes|-y)    ASSUME_YES=1 ;;
        --dry-run)   DRY_RUN=1 ;;
        --announce)  ANNOUNCE_ONLY=1 ;;
        -h|--help)   sed -n '2,/^source/p' "$0" | sed '$d; s/^# \{0,1\}//'; exit 0 ;;
        *) die "unknown option: $arg (see --help)" ;;
    esac
done
[ "$DRY_RUN" = 0 ] || [ -n "$BUMP" ] || die "--dry-run goes with a version argument: scripts/release.sh patch --dry-run"
FULL=0
if [ -n "$BUMP" ]; then # a whole release: it goes online, so it is notarized
    FULL=1; PUBLISH=1
    [ "${ALLOW_UNNOTARIZED:-0}" = 1 ] || NOTARIZE=1
fi
NOTARY_PROFILE="${NOTARY_PROFILE:-VOpenKey-notary}"
REPO="$(git -C "$ROOT" config --get remote.origin.url | sed -E 's#(git@github.com:|https://github.com/)##; s#\.git$##')"
VERSION_SH="$ROOT/scripts/version.sh"
EDIT_FILES=("Sources/OpenKey/macOS/OpenKey.xcodeproj/project.pbxproj" "Sources/OpenKey/win32/OpenKey/OpenKey/OpenKey.rc" "CHANGELOG.md")
WINDOWS_WORKFLOW=".github/workflows/release-windows.yml"

# if something goes wrong after the version was raised, the files go back to what they were
EDITED=0
on_exit() {
    local status=$?
    if [ "$status" -ne 0 ] && [ "$EDITED" = 1 ]; then
        git -C "$ROOT" checkout -- "${EDIT_FILES[@]}" 2>/dev/null && warn "the release did not finish: the version change was undone"
    fi
}
trap on_exit EXIT

need_gh() {
    command -v gh >/dev/null || die "this needs the GitHub CLI (brew install gh) and 'gh auth login'"
    gh auth status >/dev/null 2>&1 || die "gh is not logged in: run 'gh auth login'"
}
# The Windows zip is built by GitHub Actions. When GitHub will not run them, the release must not stop half-way (3.7.35, 2026-12-02: it was
# published, then stopped at "Actions has been disabled for this repository"). GitHub can block Actions on a fork by itself, and then the
# repository's setting still reads "enabled": only a dispatch tells. A dispatch to a branch that does not exist starts nothing, and GitHub
# answers it with that same refusal when Actions are blocked, or with "No ref found" when they work. Prints why Windows cannot be built
# (nothing when it can, or when GitHub could not be asked: the dispatch at the end tells then).
ACTIONS_PROBE_REF="release-sh-probe-no-such-branch"
actions_problem() {
    local enabled state answer
    enabled="$(gh api "repos/$REPO/actions/permissions" --jq .enabled 2>/dev/null)" || return 0
    if [ "$enabled" != true ]; then
        echo "GitHub Actions are turned off on $REPO (https://github.com/$REPO/settings/actions, 'Allow all actions')"; return 0
    fi
    state="$(gh api "repos/$REPO/actions/workflows/release-windows.yml" --jq .state 2>/dev/null)" || return 0
    if [ "$state" != active ]; then
        echo "the workflow release-windows.yml is '$state' on $REPO (gh workflow enable release-windows.yml --repo $REPO)"; return 0
    fi
    answer="$(gh api -X POST "repos/$REPO/actions/workflows/release-windows.yml/dispatches" -f "ref=$ACTIONS_PROBE_REF" 2>&1)"
    if grep -qi "has been disabled" <<< "$answer"; then
        echo "GitHub refuses to run Actions on $REPO (\"Actions has been disabled for this repository\") although its setting says they are on: GitHub blocked them itself. The reason is shown on https://github.com/$REPO/actions when signed in, and GitHub Support can lift it"
    fi
}
# Windows is left out of this run, with the reason and the way to add it later: the macOS release goes out, version.json announces macOS only
# (the Windows app keeps offering the version it has), and "current --yes" adds the Windows zip and announces it once GitHub runs Actions again.
skip_windows() { # <reason>
    warn "$1"
    warn "this release goes out for macOS only, the Windows app is not offered it yet. When GitHub runs Actions again: scripts/release.sh current --yes (adds the Windows zip and the Linux package and announces them)"
    WINDOWS=0
    WINDOWS_SKIPPED="$1"
}
WINDOWS_SKIPPED=""
# Releases are made from master. When the work is on another branch (and committed), bring it to master first: switch to master and
# merge the branch into it, so that "publish" works from wherever the project happens to be checked out. A merge that does not go
# through cleanly is undone and the release stops before anything was changed.
switch_to_master() {
    local branch; branch="$(git -C "$ROOT" rev-parse --abbrev-ref HEAD)"
    [ "$branch" = master ] && return 0
    [ "$branch" != HEAD ] || die "releases are made from the master branch, and HEAD is detached: git checkout master"
    [ -z "$(git -C "$ROOT" status --porcelain)" ] || die "you are on '$branch', not master, and there are uncommitted changes: commit or stash them first"
    if [ "$DRY_RUN" = 1 ]; then
        warn "you are on '$branch': a real release would switch to master and merge '$branch' into it"
        return 0
    fi
    say "On '$branch': switching to master and merging '$branch' into it"
    git -C "$ROOT" worktree prune
    git -C "$ROOT" fetch origin master --quiet || die "cannot reach GitHub to check master"
    git -C "$ROOT" checkout -q master 2>/dev/null \
        || die "cannot switch to master (another worktree may hold it, see: git worktree list)"
    git -C "$ROOT" merge --ff-only -q origin/master 2>/dev/null || true
    if ! git -C "$ROOT" merge --no-edit -q "$branch" >/dev/null 2>&1; then
        git -C "$ROOT" merge --abort 2>/dev/null
        git -C "$ROOT" checkout -q "$branch"
        die "merging '$branch' into master has conflicts, nothing was changed. Resolve it once by hand: git checkout master && git merge $branch"
    fi
}
need_clean_master() {
    switch_to_master
    [ "$DRY_RUN" = 1 ] || [ "$(git -C "$ROOT" rev-parse --abbrev-ref HEAD)" = master ] || die "releases are made from the master branch"
    git -C "$ROOT" fetch origin master --quiet || die "cannot reach GitHub to check master"
    [ "$(git -C "$ROOT" rev-list --count HEAD..origin/master)" = 0 ] || die "master is behind origin/master: git pull first"
}
need_clean_tree() {
    [ "$DRY_RUN" = 1 ] && return 0
    [ -z "$(git -C "$ROOT" status --porcelain)" ] || die "there are uncommitted changes, commit or stash them first (the release makes its own commit):
$(git -C "$ROOT" status --short | sed 's/^/    /')"
}

# --- announce only --------------------------------------------------------------------------------------------------
announce_release() {
    local flag=""; [ "$WINDOWS" = 1 ] || flag="--no-windows"
    "$VERSION_SH" announce $flag
    git -C "$ROOT" add version.json
    if git -C "$ROOT" diff --cached --quiet; then say "version.json already says this version"; return; fi
    git -C "$ROOT" commit -q -m "release: announce $(setting MARKETING_VERSION) in version.json"
    git -C "$ROOT" push -q origin HEAD:master
    say "Pushed: from now on the apps tell users about $(setting MARKETING_VERSION)"
}
if [ "$ANNOUNCE_ONLY" = 1 ]; then
    need_gh; need_clean_master; need_clean_tree
    announce_release
    exit 0
fi

# --- checks, before anything is changed -----------------------------------------------------------------------------
python3 "$ROOT/scripts/check-shell-pipes.py" >&2 || die "a script has a pipe that fails at random, see above"
# an SF Symbol newer than the oldest macOS the app runs on shows nothing there, and no compiler sees it
python3 "$ROOT/scripts/check-sf-symbols.py" >&2 || die "an SF Symbol is missing on the oldest macOS the app supports, see above"
if [ "$PUBLISH" = 1 ] && [ "$NOTARIZE" = 0 ] && [ "${ALLOW_UNNOTARIZED:-0}" != 1 ]; then
    die "--publish needs --notarize: an app that is not notarized cannot be opened on other Macs without a warning (ALLOW_UNNOTARIZED=1 to override)"
fi
if [ "$NOTARIZE" = 1 ]; then
    xcrun notarytool history --keychain-profile "$NOTARY_PROFILE" >/dev/null 2>&1 \
        || die "no notarytool profile named '$NOTARY_PROFILE' in the keychain. Create it once with:
  xcrun notarytool store-credentials $NOTARY_PROFILE --apple-id <your apple id> --team-id <team id> --password <app-specific password>"
fi
[ "$PUBLISH" = 1 ] && need_gh
if [ "$FULL" = 1 ]; then
    need_clean_master
    need_clean_tree
    if [ "$WINDOWS" = 1 ]; then
        git -C "$ROOT" ls-files --error-unmatch "$WINDOWS_WORKFLOW" >/dev/null 2>&1 \
            || die "$WINDOWS_WORKFLOW is not committed: without it GitHub does not build the Windows version (--no-windows to skip it)"
        PROBLEM="$(actions_problem)"
        [ -z "$PROBLEM" ] || skip_windows "the Windows version cannot be built: $PROBLEM"
        [ -z "$PROBLEM" ] || LINUX=0 # the same GitHub Actions build it
    fi
    NEXT="$("$VERSION_SH" next "$BUMP")" # a plain assignment: when version.sh refuses the version the script stops here
    read -r NEXT_VERSION NEXT_BUILD <<< "$NEXT"
    [ -n "$NEXT_VERSION" ] && [ -n "$NEXT_BUILD" ] || die "could not work out the next version"
    TAG="v$NEXT_VERSION"
    RESUME_RELEASE=0
    if gh release view "$TAG" --repo "$REPO" >/dev/null 2>&1; then
        if [ "$BUMP" = current ]; then
            RESUME_RELEASE=1
        else
            die "release $TAG already exists on $REPO"
        fi
    fi
    if [ "$RESUME_RELEASE" = 0 ]; then
        git -C "$ROOT" rev-parse -q --verify "refs/tags/$TAG" >/dev/null && die "tag $TAG already exists"
    fi

    # The notes come before anything is changed or built: a missing file must cost seconds here, not an hour of notarizing and a release with
    # GitHub's own description (marketing/releases/notes/<version>.md, see scripts/release-notes.sh).
    require_release_notes "$NEXT_VERSION" "$REPO" "v"

    say "Plan"
    {
        if [ "$RESUME_RELEASE" = 1 ]; then
            echo "  $APP_NAME $(setting MARKETING_VERSION) (build $(setting CURRENT_PROJECT_VERSION))"
            echo "  Release $TAG is already on $REPO. Resuming and completing the release:"
            echo "  1. ensure $DISPLAY_NAME.app and dmg are built and present"
            echo "  2. ensure assets are uploaded to GitHub release $TAG"
            [ "$WINDOWS" = 1 ] && echo "  3. wait for or trigger GitHub Actions Windows build ($APP_NAME-*-Windows.zip)"
            [ "$LINUX" = 1 ] && echo "     and for the Linux package ($APP_NAME-*-linux-amd64.deb)"
            echo "  4. announce version in version.json and push to master"
        else
            echo "  $APP_NAME $(setting MARKETING_VERSION) (build $(setting CURRENT_PROJECT_VERSION))  ->  $NEXT_VERSION (build $NEXT_BUILD)"
            echo "  1. raise the version in the Xcode project, the Windows resources and the change log"
            if [ "$NOTARIZE" = 1 ]; then echo "  2. build, sign and notarize $DISPLAY_NAME.app and the dmg"; else echo "  2. build and sign $DISPLAY_NAME.app and the dmg (NOT notarized)"; fi
            echo "  3. commit and push to master, create the GitHub release $TAG on $REPO with the dmg"
            [ "$WINDOWS" = 1 ] && echo "  4. wait for GitHub Actions to build the Windows version and attach it to the release"
            [ "$LINUX" = 1 ] && echo "     and the Linux package (the release does not stop when this one fails)"
            echo "  5. write the version in version.json and push it: only then does the Windows app offer the update (the Mac app already does, from step 3)"
        fi
    } >&2
    [ "$DRY_RUN" = 1 ] && { say "Dry run: every check passed, nothing was changed"; exit 0; }
    if [ "$ASSUME_YES" != 1 ]; then
        [ -t 0 ] || die "no terminal to ask on, use --yes"
        read -r -p "Go ahead? This puts a release online. [y/N] " answer
        case "$answer" in [yY]*) ;; *) die "cancelled" ;; esac
    fi

    "$VERSION_SH" bump "$BUMP"
    EDITED=1
fi

IDENTITY="$(find_identity)"
[ -n "$IDENTITY" ] || die "no 'Developer ID Application' certificate in the keychain (set SIGN_IDENTITY to use another)"
VERSION="$(setting MARKETING_VERSION)"; BUILD="$(setting CURRENT_PROJECT_VERSION)"
[ -n "$VERSION" ] && [ -n "$BUILD" ] || die "could not read the version from the Xcode project"
say "Releasing $APP_NAME $VERSION (build $BUILD)"
# Also for a release made without a bump argument (--publish alone): its version is only known here.
[ "$PUBLISH" = 1 ] && require_release_notes "$VERSION" "$REPO" "v"

BUILD_DIR="$ROOT/build/release"
DIST_DIR="$ROOT/dist"
DMG="$DIST_DIR/$APP_NAME-$VERSION.dmg"

SKIP_BUILD=0
if [ "${RESUME_RELEASE:-0}" = 1 ] && [ -f "$DMG" ] && [ -f "$DMG.sha256" ]; then
    if codesign --verify "$DMG" >/dev/null 2>&1 && { [ "$NOTARIZE" = 0 ] || xcrun stapler validate "$DMG" >/dev/null 2>&1; }; then
        say "Disk image $(basename "$DMG") is already built, notarized and verified; reusing it"
        SKIP_BUILD=1
        LATEST_DMG="$DIST_DIR/$APP_NAME.dmg"
        cp "$DMG" "$LATEST_DMG"
    fi
fi

if [ "$SKIP_BUILD" = 0 ]; then
    rm -rf "$BUILD_DIR" "$BUILD_DIR.log" "$ROOT/build/dmg"
    mkdir -p "$BUILD_DIR" "$DIST_DIR"

    # --- build and sign -------------------------------------------------------------------------------------------------
    APP="$(build_app Release "$BUILD_DIR" CODE_SIGN_INJECT_BASE_ENTITLEMENTS=NO ENABLE_HARDENED_RUNTIME=YES OTHER_CODE_SIGN_FLAGS="--timestamp")"
    [ -d "$APP" ] || die "build did not produce $APP"

    say "Checking the signature"
    codesign --verify --deep --strict --verbose=2 "$APP" 2>&1 | sed 's/^/    /' >&2
    SIGNING="$(codesign -dv --verbose=4 "$APP" 2>&1)"
    grep -q "flags=.*runtime" <<< "$SIGNING" || die "the app is not signed with the hardened runtime, Apple would refuse to notarize it"
    grep -q "Timestamp=" <<< "$SIGNING" || die "the signature has no secure timestamp, Apple would refuse to notarize it"
    echo "    architectures: $(lipo -archs "$APP/Contents/MacOS/$DISPLAY_NAME")" >&2
    echo "    identity:      $(echo "$SIGNING" | sed -n 's/^Authority=\(Developer ID Application.*\)$/\1/p' | head -1)" >&2

    # --- notarization -----------------------------------------------------------------------------------------------------
    # submit <file>: waits for Apple's verdict, shows the log when it is not "Accepted"
    notarize() {
        local file="$1" result
        say "Notarizing $(basename "$file") (this takes a few minutes)"
        if ! result="$(xcrun notarytool submit "$file" --keychain-profile "$NOTARY_PROFILE" --wait 2>&1)"; then
            echo "$result" >&2; die "notarization failed"
        fi
        echo "$result" | sed 's/^/    /' >&2
        if ! grep -q "status: Accepted" <<< "$result"; then
            local id; id="$(echo "$result" | sed -n 's/^ *id: //p' | head -1)"
            [ -n "$id" ] && xcrun notarytool log "$id" --keychain-profile "$NOTARY_PROFILE" >&2
            die "Apple did not accept $(basename "$file")"
        fi
    }

    if [ "$NOTARIZE" = 1 ]; then
        ZIP="$ROOT/build/$APP_NAME-notarize.zip"
        rm -f "$ZIP"; ditto -c -k --keepParent "$APP" "$ZIP"
        notarize "$ZIP"
        say "Stapling the ticket to the app"
        xcrun stapler staple "$APP" >&2
    fi

    # --- disk image -------------------------------------------------------------------------------------------------------
    say "Making $(basename "$DMG")"
    STAGING="$ROOT/build/dmg/$APP_NAME"
    mkdir -p "$STAGING"
    ditto "$APP" "$STAGING/$DISPLAY_NAME.app"
    ln -s /Applications "$STAGING/Applications"
    rm -f "$DMG"
    hdiutil create -volname "$DISPLAY_NAME $VERSION" -srcfolder "$STAGING" -ov -format UDZO -fs HFS+ "$DMG" >/dev/null
    codesign --force --sign "$IDENTITY" --timestamp "$DMG"

    if [ "$NOTARIZE" = 1 ]; then
        notarize "$DMG"
        say "Stapling the ticket to the disk image"
        xcrun stapler staple "$DMG" >&2
        xcrun stapler validate "$DMG" >&2
    fi

    ( cd "$DIST_DIR" && shasum -a 256 "$(basename "$DMG")" > "$(basename "$DMG").sha256" )

    # The same file under a name without the version, attached to every release too: GitHub sends
    #   https://github.com/<repo>/releases/latest/download/VOpenKey.dmg
    # to this file of the newest release, so the website links to that address and never has to change it. (The app updates itself from
    # VOpenKey-<version>.dmg, it does not use this copy.)
    LATEST_DMG="$DIST_DIR/$APP_NAME.dmg"
    cp "$DMG" "$LATEST_DMG"

    # --- what macOS thinks of it ------------------------------------------------------------------------------------------
    say "Gatekeeper's verdict"
    spctl -a -vv -t exec "$STAGING/$DISPLAY_NAME.app" 2>&1 | sed 's/^/    /' >&2 || true
    if [ "$NOTARIZE" = 0 ]; then
        warn "not notarized: it runs on this Mac, but another Mac will warn that it cannot check it for malicious software. Use --notarize for a release."
    fi
fi

# --- GitHub release ---------------------------------------------------------------------------------------------------
# The names are read whole before they are searched. "gh ... | grep -q" under pipefail answers "not there" for a file that is there: grep
# leaves at the first match, gh dies of SIGPIPE on its next line and the pipeline fails (3.7.38 stopped on this; 9 of 100 calls).
release_has() { # <tag> <file name pattern>
    local names
    names="$(gh release view "$1" --repo "$REPO" --json assets --jq '.assets[].name')" || return 1
    grep -q "$2" <<< "$names"
}
# The id of a run of the workflow that has not finished, or nothing (also when GitHub could not be asked: the caller asks again).
pending_run() { # <workflow file>
    gh run list --repo "$REPO" --workflow "$1" --json databaseId,status \
        --jq '[.[] | select(.status != "completed") | .databaseId][0] // empty' 2>/dev/null || true
}
wait_for_windows() { # <tag> <commit>
    local tag="$1" sha="$2" run="" i status conclusion url zip="^$APP_NAME-.*-Windows.zip$"
    if release_has "$tag" "$zip" 2>/dev/null; then
        say "The Windows version is already on the release"
        return 0
    fi

    say "Waiting for GitHub Actions to build the Windows version (a few minutes)"
    for i in $(seq 1 4); do
        run="$(pending_run release-windows.yml)"
        [ -n "$run" ] && break
        sleep 5
    done
    if [ -z "$run" ]; then
        say "GitHub did not start the Windows build automatically, dispatching workflow..."
        # GitHub refusing to run Actions is not something a change in the project fixes: the macOS release is finished without Windows.
        local refused
        if ! refused="$(gh workflow run release-windows.yml --repo "$REPO" -f "tag=$tag" 2>&1)"; then
            echo "$refused" >&2
            skip_windows "GitHub did not start the Windows build: $(actions_problem | grep . || echo "$refused" | tail -1)"
            return 0
        fi
        for i in $(seq 1 12); do
            sleep 5
            run="$(pending_run release-windows.yml)"
            [ -n "$run" ] && break
        done
    fi
    if [ -z "$run" ]; then
        skip_windows "GitHub accepted the Windows build but did not start it within a minute$(actions_problem | sed 's/^/: /')"
        return 0
    fi
    url="https://github.com/$REPO/actions/runs/$run"
    say "Windows build in progress ($run): $url"
    while true; do
        status="$(gh run view "$run" --repo "$REPO" --json status --jq .status)"
        [ "$status" = completed ] && break
        sleep 15
    done
    conclusion="$(gh run view "$run" --repo "$REPO" --json conclusion --jq .conclusion)"
    [ "$conclusion" = success ] || die "the Windows build ended with '$conclusion': $url
The macOS release is online (the Mac app updates itself from it) and version.json was not changed, so the Windows app is not offered the update yet.
After fixing it: gh workflow run release-windows.yml --repo $REPO -f tag=$tag   then   scripts/release.sh --announce"
    # asked a few times: one failed request or a list that is a moment behind the upload must not stop a finished release
    for i in $(seq 1 6); do
        release_has "$tag" "$zip" && break
        sleep 5
    done
    release_has "$tag" "$zip" \
        || die "the Windows build succeeded but its zip is not on the release $tag: $url"
    say "The Windows version is on the release"
}

# The Linux app looks for its package on the newest release by itself, version.json says nothing about it: a build that fails is told and
# never stops the release of the others.
wait_for_linux() { # <tag>
    local tag="$1" run="" i later="gh workflow run release-linux.yml --repo $REPO -f tag=$1"
    linux_is_there() { release_has "$tag" "^$APP_NAME-.*-linux-amd64.deb$" 2>/dev/null; }
    if linux_is_there; then say "The Linux package is already on the release"; return 0; fi
    say "Waiting for GitHub Actions to build the Linux package (a few minutes)"
    run="$(pending_run release-linux.yml)"
    if [ -z "$run" ] && gh workflow run release-linux.yml --repo "$REPO" -f "tag=$tag" >&2; then
        for i in $(seq 1 12); do
            sleep 5
            run="$(pending_run release-linux.yml)"
            [ -n "$run" ] && break
        done
    fi
    [ -z "$run" ] || gh run watch "$run" --repo "$REPO" --interval 15 >/dev/null 2>&1 || true
    if linux_is_there; then say "The Linux package is on the release"; return 0; fi
    warn "there is no Linux package on $tag${run:+, see https://github.com/$REPO/actions/runs/$run}. To add it later: $later"
}

if [ "$PUBLISH" = 1 ]; then
    TAG="v$VERSION"
    if [ "${RESUME_RELEASE:-0}" = 0 ]; then
        gh release view "$TAG" --repo "$REPO" >/dev/null 2>&1 && die "release $TAG already exists on $REPO (raise the version first)"
    fi
    if [ "$FULL" = 1 ]; then
        say "Committing and pushing the new version"
        git -C "$ROOT" add "${EDIT_FILES[@]}"
        if ! git -C "$ROOT" diff --cached --quiet; then
            git -C "$ROOT" commit -q -m "release: $APP_NAME $VERSION (build $BUILD)"
        fi
        EDITED=0 # it is in the history now, it stays
        git -C "$ROOT" push -q origin HEAD:master
        SHA="$(git -C "$ROOT" rev-parse HEAD)"
        NOTES="$ROOT/build/release-notes.md"
        mkdir -p "$ROOT/build"
        release_notes_body "$VERSION" > "$NOTES"
        if [ "${RESUME_RELEASE:-0}" = 1 ]; then
            say "Release $TAG already exists on $REPO, ensuring assets are uploaded"
            gh release upload "$TAG" "$DMG" "$DMG.sha256" "$LATEST_DMG" --clobber --repo "$REPO"
        else
            say "Publishing $TAG on $REPO"
            gh release create "$TAG" "$DMG" "$DMG.sha256" "$LATEST_DMG" --repo "$REPO" --target "$SHA" --title "$DISPLAY_NAME $VERSION" --notes-file "$NOTES"
        fi
        if [ "$WINDOWS" = 1 ]; then wait_for_windows "$TAG" "$SHA"; fi
        [ -z "$WINDOWS_SKIPPED" ] || LINUX=0
        announce_release
        if [ "$LINUX" = 1 ]; then wait_for_linux "$TAG"; fi
        say "Released: https://github.com/$REPO/releases/tag/$TAG"
        [ -z "$WINDOWS_SKIPPED" ] || warn "macOS only, Windows and Linux were left out: $WINDOWS_SKIPPED. Once GitHub runs Actions again: scripts/release.sh current --yes"
        say "Always the newest version, for the website: https://github.com/$REPO/releases/latest/download/$APP_NAME.dmg"
    else
        say "Publishing $TAG on $REPO"
        NOTES="$ROOT/build/release-notes.md"
        mkdir -p "$ROOT/build"
        release_notes_body "$VERSION" > "$NOTES"
        gh release create "$TAG" "$DMG" "$DMG.sha256" "$LATEST_DMG" --repo "$REPO" --title "$DISPLAY_NAME $VERSION" --notes-file "$NOTES"
        warn "the Mac app finds this release by itself; the Windows app and the Mac apps older than the self-updating one read version.json from the master branch of $REPO: make sure the version in it ($VERSION, build $BUILD) is pushed (scripts/release.sh --announce)"
    fi
fi

say "Done"
echo "$DMG"
echo "$(cut -d' ' -f1 "$DMG.sha256")  sha256"

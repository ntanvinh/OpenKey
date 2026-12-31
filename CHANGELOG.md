# OpenKey Change Log

##### VOpenKey 3.7.38 (build 116): (31/12/2026)
- feat(linux): VOpenKey AI for Linux: an IBus input method with the tools of the desktop versions, a .deb for Ubuntu 24.04 and later (Linux Mint 22), released with every version
- feat(linux): install the AI that runs on the computer (Ollama and a model) from Settings > AI, and an MCP server (vopenkey --mcp)
- fix(convert): the code table converter keeps capital letters with marks ("Đường Ấn" became "đường ấn") and converts the last letter right, on every platform
- fix(windows): the offline dictionary and the import of settings compile again
- feat(mcp): bundle the VOpenKey AI MCP server in the macOS app
- feat(ai): Settings > AI lists only the AI programs (Codex, Claude Code, Antigravity) installed on this computer; with none, it offers the services and the AI that runs on the computer (macOS and Windows)
- feat(ai): pin favourite AI conversions and write your own (tab "Yêu thích", button "Tuỳ chỉnh…"), on macOS and Windows

##### VOpenKey 3.7.37 (build 115): (15/12/2026)
- feat(mcp): bundle the VOpenKey AI MCP server in the macOS app
- fix(panels): keep the suggestion bar above always-on-top chat windows

##### VOpenKey 3.7.36 (build 114): (10/12/2026)
- fix(secure-input): type Vietnamese with macOS' input source while secure input is on
- ci: move product-docs check into its own workflow, drop msbuild.yml
- fix(icon): inset the macOS app icon to Apple's 824 px grid with shadow
- fix(permissions): require only Accessibility on macOS, drop Input Monitoring

##### VOpenKey 3.7.35 (build 113): (01/12/2026)
- feat(macos): run on macOS 12 Monterey (2015 MacBook Pro and other older Macs)
- feat(case-bar): standard icons for Sao chép and Tra từ điển (macOS and Windows)

##### VOpenKey 3.7.34 (build 112): (29/11/2026)
- feat(english-field): switch to English in VAir Browser address field
- feat(ai): show login status and simplify the AI settings window
- fix(secure-input): name the holder of secure input more accurately, including headless browsers
- fix(windows): use MSVC-safe calls so the release build compiles
- feat(windows): ship the offline dictionary on Windows (the 3.7.33 Windows build never shipped)

##### VOpenKey 3.7.33 (build 111): (22/11/2026)
- fix(dictionary): draw badges as macOS capsule tags with centred text

##### VOpenKey 3.7.32 (build 110): (22/11/2026)
- feat(dictionary): format entries from six source formats with one parser
- feat(dictionary): add English word pronunciation and fix heavy border
- feat(dictionary): add offline dictionary lookup with a catalog

##### VOpenKey 3.7.31 (build 109): (22/11/2026)
- feat(dictionary): add English word pronunciation and fix heavy border
- feat(dictionary): add offline dictionary lookup with a catalog

##### VOpenKey 3.7.30 (build 108): (22/11/2026)
- feat(dictionary): add offline dictionary lookup with a catalog

##### VOpenKey 3.7.29 (build 107): (19/11/2026)
- feat(ai): add occasion presets in tabs and ready-made picture sizes

##### VOpenKey 3.7.28 (build 106): (13/11/2026)
- Cập nhật phiên bản.

##### VOpenKey 3.7.27 (build 105): (13/11/2026)
- docs: guard meta description length and feature text copies
- docs: say the app ships for macOS and Windows and check it in CI
- feat(tray): make the icon's accessibility label change with its state
- feat(release): attach a fixed-name Windows zip for a direct download link

##### VOpenKey 3.7.26 (build 104): (13/11/2026)
- feat(caps-lock): turn the tray icon red and show a toast on Caps Lock

##### VOpenKey 3.7.25 (build 103): (13/11/2026)
- docs(website): add open-source credit for OpenKey to product.json
- feat(release): make release.sh resumable and dispatch the Windows build
- docs(marketing): add What's New notes for 3.7.23
- fix(secure-input): show the tray warning even when language is English

##### VOpenKey 3.7.23 (build 101): (09/11/2026)
- chore(release): bump version to 3.7.22 (build 100)
- fix(secure-input): doubt the holder name macOS gives and delay the fallback
- docs(marketing): add desktop captures 01-03 and refresh store listing
- feat(windows): port agent CLIs, pictures, auto case list and update flow

##### VOpenKey 3.7.22 (build 100): (09/11/2026)
- fix(secure-input): doubt the holder name macOS gives and delay the fallback
- docs(marketing): add desktop captures 01-03 and refresh store listing
- feat(windows): port agent CLIs, pictures, auto case list and update flow

##### VOpenKey 3.7.21 (build 99): (09/11/2026)
- fix(secure-input): doubt the holder name macOS gives and delay the fallback
- docs(marketing): add desktop captures 01-03 and refresh store listing
- feat(windows): port agent CLIs, pictures, auto case list and update flow

##### VOpenKey 3.7.20 (build 98): (03/11/2026)
- feat(macOS): turn the tray icon yellow and show who holds secure input

##### VOpenKey 3.7.19 (build 97): (29/10/2026)
- fix(macOS): hide suggestion bar and learning in password fields
- feat(macOS): copy and close the AI assistant window in one action
- feat: add donate window and ready-made AI conversions on macOS and Windows
- feat(macOS): show company website and email links in the About panel
- feat(macOS): closing mark replaces the space left by an accepted suggestion
- chore: bump version to 3.7.12 (build 90) and deploy the current version
- feat(scripts): add deploy.sh to build and publish a release to GitHub
- chore: bump version to 3.7.11 (build 89)
- feat(macOS): separate default and hover transparency for suggestion bar
- feat(macOS): add transparency slider for the suggestion bar
- feat(macOS): editable suggestion app exclusions with master switch
- docs(windows): UI test verified on the CI runner, trail note
- fix(windows-ui-test): test window in a renamed PowerShell (terminals are excluded from suggestions), pointer out of the way
- fix(windows-ui-test): FindWindow got an empty title instead of none
- fix(windows): load dictionaries before the hooks, wider AI buttons, patient UI test
- ci(windows): run on changes of the UI test script too
- fix(windows-ui-test): the key table was hidden by the parameter of the same name
- fix(windows): make portable engine code build with mingw and MSVC
- feat(windows): name VOpenKey AI everywhere, Esc hides the bar on macOS too, Windows UI test
- feat(windows): port suggestion bar, snippets, case list and AI assistant
- feat(macOS): add hover grace period to suggestion bar and bump to 3.7.7
- feat(macOS): fade suggestion bar under the pointer and bump to 3.7.6
- docs(marketing): polish 3.7.5 release notes wording
- chore(marketing): add privacy policy, release notes and store listing links
- chore(marketing): add store listing texts and refresh desktop screenshots
- chore(marketing): add screenshot capture notes and refresh AI assistant image
- chore(marketing): refresh desktop feature screenshots
- feat(macOS): handle ⌘W in settings and add feature screenshots
- chore: bump version to 3.7.5 (build 83)
- feat(macOS): confirm abbreviations on the suggestion bar before replacing
- ... và 11 thay đổi khác.

##### VOpenKey 3.7.18 (build 96): (29/10/2026)
- feat(macOS): copy and close the AI assistant window in one action
- feat: add donate window and ready-made AI conversions on macOS and Windows
- feat(macOS): show company website and email links in the About panel
- feat(macOS): closing mark replaces the space left by an accepted suggestion
- chore: bump version to 3.7.12 (build 90) and deploy the current version
- feat(scripts): add deploy.sh to build and publish a release to GitHub
- chore: bump version to 3.7.11 (build 89)
- feat(macOS): separate default and hover transparency for suggestion bar
- feat(macOS): add transparency slider for the suggestion bar
- feat(macOS): editable suggestion app exclusions with master switch
- docs(windows): UI test verified on the CI runner, trail note
- fix(windows-ui-test): test window in a renamed PowerShell (terminals are excluded from suggestions), pointer out of the way
- fix(windows-ui-test): FindWindow got an empty title instead of none
- fix(windows): load dictionaries before the hooks, wider AI buttons, patient UI test
- ci(windows): run on changes of the UI test script too
- fix(windows-ui-test): the key table was hidden by the parameter of the same name
- fix(windows): make portable engine code build with mingw and MSVC
- feat(windows): name VOpenKey AI everywhere, Esc hides the bar on macOS too, Windows UI test
- feat(windows): port suggestion bar, snippets, case list and AI assistant
- feat(macOS): add hover grace period to suggestion bar and bump to 3.7.7
- feat(macOS): fade suggestion bar under the pointer and bump to 3.7.6
- docs(marketing): polish 3.7.5 release notes wording
- chore(marketing): add privacy policy, release notes and store listing links
- chore(marketing): add store listing texts and refresh desktop screenshots
- chore(marketing): add screenshot capture notes and refresh AI assistant image
- chore(marketing): refresh desktop feature screenshots
- feat(macOS): handle ⌘W in settings and add feature screenshots
- chore: bump version to 3.7.5 (build 83)
- feat(macOS): confirm abbreviations on the suggestion bar before replacing
- feat(macOS): add auto-update from GitHub releases and fixed download link
- ... và 10 thay đổi khác.

##### VOpenKey 3.7.17 (build 95): (29/10/2026)
- feat: add donate window and ready-made AI conversions on macOS and Windows
- feat(macOS): show company website and email links in the About panel
- feat(macOS): closing mark replaces the space left by an accepted suggestion
- chore: bump version to 3.7.12 (build 90) and deploy the current version
- feat(scripts): add deploy.sh to build and publish a release to GitHub
- chore: bump version to 3.7.11 (build 89)
- feat(macOS): separate default and hover transparency for suggestion bar
- feat(macOS): add transparency slider for the suggestion bar
- feat(macOS): editable suggestion app exclusions with master switch
- docs(windows): UI test verified on the CI runner, trail note
- fix(windows-ui-test): test window in a renamed PowerShell (terminals are excluded from suggestions), pointer out of the way
- fix(windows-ui-test): FindWindow got an empty title instead of none
- fix(windows): load dictionaries before the hooks, wider AI buttons, patient UI test
- ci(windows): run on changes of the UI test script too
- fix(windows-ui-test): the key table was hidden by the parameter of the same name
- fix(windows): make portable engine code build with mingw and MSVC
- feat(windows): name VOpenKey AI everywhere, Esc hides the bar on macOS too, Windows UI test
- feat(windows): port suggestion bar, snippets, case list and AI assistant
- feat(macOS): add hover grace period to suggestion bar and bump to 3.7.7
- feat(macOS): fade suggestion bar under the pointer and bump to 3.7.6
- docs(marketing): polish 3.7.5 release notes wording
- chore(marketing): add privacy policy, release notes and store listing links
- chore(marketing): add store listing texts and refresh desktop screenshots
- chore(marketing): add screenshot capture notes and refresh AI assistant image
- chore(marketing): refresh desktop feature screenshots
- feat(macOS): handle ⌘W in settings and add feature screenshots
- chore: bump version to 3.7.5 (build 83)
- feat(macOS): confirm abbreviations on the suggestion bar before replacing
- feat(macOS): add auto-update from GitHub releases and fixed download link
- feat(macOS): add AI wait progress UI and Codex picture button
- ... và 9 thay đổi khác.

##### VOpenKey 3.7.16 (build 94): (29/10/2026)
- feat: add donate window and ready-made AI conversions on macOS and Windows
- feat(macOS): show company website and email links in the About panel
- feat(macOS): closing mark replaces the space left by an accepted suggestion
- chore: bump version to 3.7.12 (build 90) and deploy the current version
- feat(scripts): add deploy.sh to build and publish a release to GitHub
- chore: bump version to 3.7.11 (build 89)
- feat(macOS): separate default and hover transparency for suggestion bar
- feat(macOS): add transparency slider for the suggestion bar
- feat(macOS): editable suggestion app exclusions with master switch
- docs(windows): UI test verified on the CI runner, trail note
- fix(windows-ui-test): test window in a renamed PowerShell (terminals are excluded from suggestions), pointer out of the way
- fix(windows-ui-test): FindWindow got an empty title instead of none
- fix(windows): load dictionaries before the hooks, wider AI buttons, patient UI test
- ci(windows): run on changes of the UI test script too
- fix(windows-ui-test): the key table was hidden by the parameter of the same name
- fix(windows): make portable engine code build with mingw and MSVC
- feat(windows): name VOpenKey AI everywhere, Esc hides the bar on macOS too, Windows UI test
- feat(windows): port suggestion bar, snippets, case list and AI assistant
- feat(macOS): add hover grace period to suggestion bar and bump to 3.7.7
- feat(macOS): fade suggestion bar under the pointer and bump to 3.7.6
- docs(marketing): polish 3.7.5 release notes wording
- chore(marketing): add privacy policy, release notes and store listing links
- chore(marketing): add store listing texts and refresh desktop screenshots
- chore(marketing): add screenshot capture notes and refresh AI assistant image
- chore(marketing): refresh desktop feature screenshots
- feat(macOS): handle ⌘W in settings and add feature screenshots
- chore: bump version to 3.7.5 (build 83)
- feat(macOS): confirm abbreviations on the suggestion bar before replacing
- feat(macOS): add auto-update from GitHub releases and fixed download link
- feat(macOS): add AI wait progress UI and Codex picture button
- ... và 9 thay đổi khác.

##### VOpenKey 3.7.15 (build 93): (29/10/2026)
- feat(macOS): show company website and email links in the About panel
- feat(macOS): closing mark replaces the space left by an accepted suggestion
- chore: bump version to 3.7.12 (build 90) and deploy the current version
- feat(scripts): add deploy.sh to build and publish a release to GitHub
- chore: bump version to 3.7.11 (build 89)
- feat(macOS): separate default and hover transparency for suggestion bar
- feat(macOS): add transparency slider for the suggestion bar
- feat(macOS): editable suggestion app exclusions with master switch
- docs(windows): UI test verified on the CI runner, trail note
- fix(windows-ui-test): test window in a renamed PowerShell (terminals are excluded from suggestions), pointer out of the way
- fix(windows-ui-test): FindWindow got an empty title instead of none
- fix(windows): load dictionaries before the hooks, wider AI buttons, patient UI test
- ci(windows): run on changes of the UI test script too
- fix(windows-ui-test): the key table was hidden by the parameter of the same name
- fix(windows): make portable engine code build with mingw and MSVC
- feat(windows): name VOpenKey AI everywhere, Esc hides the bar on macOS too, Windows UI test
- feat(windows): port suggestion bar, snippets, case list and AI assistant
- feat(macOS): add hover grace period to suggestion bar and bump to 3.7.7
- feat(macOS): fade suggestion bar under the pointer and bump to 3.7.6
- docs(marketing): polish 3.7.5 release notes wording
- chore(marketing): add privacy policy, release notes and store listing links
- chore(marketing): add store listing texts and refresh desktop screenshots
- chore(marketing): add screenshot capture notes and refresh AI assistant image
- chore(marketing): refresh desktop feature screenshots
- feat(macOS): handle ⌘W in settings and add feature screenshots
- chore: bump version to 3.7.5 (build 83)
- feat(macOS): confirm abbreviations on the suggestion bar before replacing
- feat(macOS): add auto-update from GitHub releases and fixed download link
- feat(macOS): add AI wait progress UI and Codex picture button
- feat(macOS): use Codex, Claude Code and Antigravity CLIs as the AI
- ... và 8 thay đổi khác.

##### VOpenKey 3.7.14 (build 92): (27/10/2026)
- chore: bump version to 3.7.12 (build 90) and deploy the current version
- feat(scripts): add deploy.sh to build and publish a release to GitHub
- chore: bump version to 3.7.11 (build 89)
- feat(macOS): separate default and hover transparency for suggestion bar
- feat(macOS): add transparency slider for the suggestion bar
- feat(macOS): editable suggestion app exclusions with master switch
- docs(windows): UI test verified on the CI runner, trail note
- fix(windows-ui-test): test window in a renamed PowerShell (terminals are excluded from suggestions), pointer out of the way
- fix(windows-ui-test): FindWindow got an empty title instead of none
- fix(windows): load dictionaries before the hooks, wider AI buttons, patient UI test
- ci(windows): run on changes of the UI test script too
- fix(windows-ui-test): the key table was hidden by the parameter of the same name
- fix(windows): make portable engine code build with mingw and MSVC
- feat(windows): name VOpenKey AI everywhere, Esc hides the bar on macOS too, Windows UI test
- feat(windows): port suggestion bar, snippets, case list and AI assistant
- feat(macOS): add hover grace period to suggestion bar and bump to 3.7.7
- feat(macOS): fade suggestion bar under the pointer and bump to 3.7.6
- docs(marketing): polish 3.7.5 release notes wording
- chore(marketing): add privacy policy, release notes and store listing links
- chore(marketing): add store listing texts and refresh desktop screenshots
- chore(marketing): add screenshot capture notes and refresh AI assistant image
- chore(marketing): refresh desktop feature screenshots
- feat(macOS): handle ⌘W in settings and add feature screenshots
- chore: bump version to 3.7.5 (build 83)
- feat(macOS): confirm abbreviations on the suggestion bar before replacing
- feat(macOS): add auto-update from GitHub releases and fixed download link
- feat(macOS): add AI wait progress UI and Codex picture button
- feat(macOS): use Codex, Claude Code and Antigravity CLIs as the AI
- feat(macOS): add case bar and bump to v3.6.7
- refactor: complete VOpenKey AI rebrand, bump to 3.6.6
- ... và 6 thay đổi khác.

##### VOpenKey 3.7.13 (build 91): (27/10/2026)
- chore: bump version to 3.7.12 (build 90) and deploy the current version
- feat(scripts): add deploy.sh to build and publish a release to GitHub
- chore: bump version to 3.7.11 (build 89)
- feat(macOS): separate default and hover transparency for suggestion bar
- feat(macOS): add transparency slider for the suggestion bar
- feat(macOS): editable suggestion app exclusions with master switch
- docs(windows): UI test verified on the CI runner, trail note
- fix(windows-ui-test): test window in a renamed PowerShell (terminals are excluded from suggestions), pointer out of the way
- fix(windows-ui-test): FindWindow got an empty title instead of none
- fix(windows): load dictionaries before the hooks, wider AI buttons, patient UI test
- ci(windows): run on changes of the UI test script too
- fix(windows-ui-test): the key table was hidden by the parameter of the same name
- fix(windows): make portable engine code build with mingw and MSVC
- feat(windows): name VOpenKey AI everywhere, Esc hides the bar on macOS too, Windows UI test
- feat(windows): port suggestion bar, snippets, case list and AI assistant
- feat(macOS): add hover grace period to suggestion bar and bump to 3.7.7
- feat(macOS): fade suggestion bar under the pointer and bump to 3.7.6
- docs(marketing): polish 3.7.5 release notes wording
- chore(marketing): add privacy policy, release notes and store listing links
- chore(marketing): add store listing texts and refresh desktop screenshots
- chore(marketing): add screenshot capture notes and refresh AI assistant image
- chore(marketing): refresh desktop feature screenshots
- feat(macOS): handle ⌘W in settings and add feature screenshots
- chore: bump version to 3.7.5 (build 83)
- feat(macOS): confirm abbreviations on the suggestion bar before replacing
- feat(macOS): add auto-update from GitHub releases and fixed download link
- feat(macOS): add AI wait progress UI and Codex picture button
- feat(macOS): use Codex, Claude Code and Antigravity CLIs as the AI
- feat(macOS): add case bar and bump to v3.6.7
- refactor: complete VOpenKey AI rebrand, bump to 3.6.6
- ... và 6 thay đổi khác.

##### VOpenKey 3.7.12 (build 90): (26/10/2026)
- feat(scripts): add deploy.sh to build and publish a release to GitHub
- chore: bump version to 3.7.11 (build 89)
- feat(macOS): separate default and hover transparency for suggestion bar
- feat(macOS): add transparency slider for the suggestion bar
- feat(macOS): editable suggestion app exclusions with master switch
- docs(windows): UI test verified on the CI runner, trail note
- fix(windows-ui-test): test window in a renamed PowerShell (terminals are excluded from suggestions), pointer out of the way
- fix(windows-ui-test): FindWindow got an empty title instead of none
- fix(windows): load dictionaries before the hooks, wider AI buttons, patient UI test
- ci(windows): run on changes of the UI test script too
- fix(windows-ui-test): the key table was hidden by the parameter of the same name
- fix(windows): make portable engine code build with mingw and MSVC
- feat(windows): name VOpenKey AI everywhere, Esc hides the bar on macOS too, Windows UI test
- feat(windows): port suggestion bar, snippets, case list and AI assistant
- feat(macOS): add hover grace period to suggestion bar and bump to 3.7.7
- feat(macOS): fade suggestion bar under the pointer and bump to 3.7.6
- docs(marketing): polish 3.7.5 release notes wording
- chore(marketing): add privacy policy, release notes and store listing links
- chore(marketing): add store listing texts and refresh desktop screenshots
- chore(marketing): add screenshot capture notes and refresh AI assistant image
- chore(marketing): refresh desktop feature screenshots
- feat(macOS): handle ⌘W in settings and add feature screenshots
- chore: bump version to 3.7.5 (build 83)
- feat(macOS): confirm abbreviations on the suggestion bar before replacing
- feat(macOS): add auto-update from GitHub releases and fixed download link
- feat(macOS): add AI wait progress UI and Codex picture button
- feat(macOS): use Codex, Claude Code and Antigravity CLIs as the AI
- feat(macOS): add case bar and bump to v3.6.7
- refactor: complete VOpenKey AI rebrand, bump to 3.6.6
- feat: add diagnostic logging for typing issues
- ... và 5 thay đổi khác.

##### VOpenKey 3.7.11 (build 89): (26/10/2026)
- feat(macOS): separate default and hover transparency for suggestion bar
- feat(macOS): add transparency slider for the suggestion bar
- feat(macOS): editable suggestion app exclusions with master switch
- docs(windows): UI test verified on the CI runner, trail note
- fix(windows-ui-test): test window in a renamed PowerShell (terminals are excluded from suggestions), pointer out of the way
- fix(windows-ui-test): FindWindow got an empty title instead of none
- fix(windows): load dictionaries before the hooks, wider AI buttons, patient UI test
- ci(windows): run on changes of the UI test script too
- fix(windows-ui-test): the key table was hidden by the parameter of the same name
- fix(windows): make portable engine code build with mingw and MSVC
- feat(windows): name VOpenKey AI everywhere, Esc hides the bar on macOS too, Windows UI test
- feat(windows): port suggestion bar, snippets, case list and AI assistant
- feat(macOS): add hover grace period to suggestion bar and bump to 3.7.7
- feat(macOS): fade suggestion bar under the pointer and bump to 3.7.6
- docs(marketing): polish 3.7.5 release notes wording
- chore(marketing): add privacy policy, release notes and store listing links
- chore(marketing): add store listing texts and refresh desktop screenshots
- chore(marketing): add screenshot capture notes and refresh AI assistant image
- chore(marketing): refresh desktop feature screenshots
- feat(macOS): handle ⌘W in settings and add feature screenshots
- chore: bump version to 3.7.5 (build 83)
- feat(macOS): confirm abbreviations on the suggestion bar before replacing
- feat(macOS): add auto-update from GitHub releases and fixed download link
- feat(macOS): add AI wait progress UI and Codex picture button
- feat(macOS): use Codex, Claude Code and Antigravity CLIs as the AI
- feat(macOS): add case bar and bump to v3.6.7
- refactor: complete VOpenKey AI rebrand, bump to 3.6.6
- feat: add diagnostic logging for typing issues
- fix: release v3.6.3 and correct mouse word restore
- feat(macOS): add case bar text conversion feature
- ... và 3 thay đổi khác.

##### VOpenKey 3.7.10 (build 88): (26/10/2026)
- feat(macOS): add transparency slider for the suggestion bar
- feat(macOS): editable suggestion app exclusions with master switch
- docs(windows): UI test verified on the CI runner, trail note
- fix(windows-ui-test): test window in a renamed PowerShell (terminals are excluded from suggestions), pointer out of the way
- fix(windows-ui-test): FindWindow got an empty title instead of none
- fix(windows): load dictionaries before the hooks, wider AI buttons, patient UI test
- ci(windows): run on changes of the UI test script too
- fix(windows-ui-test): the key table was hidden by the parameter of the same name
- fix(windows): make portable engine code build with mingw and MSVC
- feat(windows): name VOpenKey AI everywhere, Esc hides the bar on macOS too, Windows UI test
- feat(windows): port suggestion bar, snippets, case list and AI assistant
- feat(macOS): add hover grace period to suggestion bar and bump to 3.7.7
- feat(macOS): fade suggestion bar under the pointer and bump to 3.7.6
- docs(marketing): polish 3.7.5 release notes wording
- chore(marketing): add privacy policy, release notes and store listing links
- chore(marketing): add store listing texts and refresh desktop screenshots
- chore(marketing): add screenshot capture notes and refresh AI assistant image
- chore(marketing): refresh desktop feature screenshots
- feat(macOS): handle ⌘W in settings and add feature screenshots
- chore: bump version to 3.7.5 (build 83)
- feat(macOS): confirm abbreviations on the suggestion bar before replacing
- feat(macOS): add auto-update from GitHub releases and fixed download link
- feat(macOS): add AI wait progress UI and Codex picture button
- feat(macOS): use Codex, Claude Code and Antigravity CLIs as the AI
- feat(macOS): add case bar and bump to v3.6.7
- refactor: complete VOpenKey AI rebrand, bump to 3.6.6
- feat: add diagnostic logging for typing issues
- fix: release v3.6.3 and correct mouse word restore
- feat(macOS): add case bar text conversion feature
- refactor: remove CaseBar feature and rebrand app to VOpenKey
- ... và 2 thay đổi khác.

##### VOpenKey 3.7.9 (build 87): (26/10/2026)
- docs(windows): UI test verified on the CI runner, trail note
- fix(windows-ui-test): test window in a renamed PowerShell (terminals are excluded from suggestions), pointer out of the way
- fix(windows-ui-test): FindWindow got an empty title instead of none
- fix(windows): load dictionaries before the hooks, wider AI buttons, patient UI test
- ci(windows): run on changes of the UI test script too
- fix(windows-ui-test): the key table was hidden by the parameter of the same name
- fix(windows): make portable engine code build with mingw and MSVC
- feat(windows): name VOpenKey AI everywhere, Esc hides the bar on macOS too, Windows UI test
- feat(windows): port suggestion bar, snippets, case list and AI assistant
- feat(macOS): add hover grace period to suggestion bar and bump to 3.7.7
- feat(macOS): fade suggestion bar under the pointer and bump to 3.7.6
- docs(marketing): polish 3.7.5 release notes wording
- chore(marketing): add privacy policy, release notes and store listing links
- chore(marketing): add store listing texts and refresh desktop screenshots
- chore(marketing): add screenshot capture notes and refresh AI assistant image
- chore(marketing): refresh desktop feature screenshots
- feat(macOS): handle ⌘W in settings and add feature screenshots
- chore: bump version to 3.7.5 (build 83)
- feat(macOS): confirm abbreviations on the suggestion bar before replacing
- feat(macOS): add auto-update from GitHub releases and fixed download link
- feat(macOS): add AI wait progress UI and Codex picture button
- feat(macOS): use Codex, Claude Code and Antigravity CLIs as the AI
- feat(macOS): add case bar and bump to v3.6.7
- refactor: complete VOpenKey AI rebrand, bump to 3.6.6
- feat: add diagnostic logging for typing issues
- fix: release v3.6.3 and correct mouse word restore
- feat(macOS): add case bar text conversion feature
- refactor: remove CaseBar feature and rebrand app to VOpenKey
- feat(macOS): add case conversion bar for selected text
- feat: release v3.5.7 build 69

##### VOpenKey 3.7.8 (build 86): (26/10/2026)
- docs(windows): UI test verified on the CI runner, trail note
- fix(windows-ui-test): test window in a renamed PowerShell (terminals are excluded from suggestions), pointer out of the way
- fix(windows-ui-test): FindWindow got an empty title instead of none
- fix(windows): load dictionaries before the hooks, wider AI buttons, patient UI test
- ci(windows): run on changes of the UI test script too
- fix(windows-ui-test): the key table was hidden by the parameter of the same name
- fix(windows): make portable engine code build with mingw and MSVC
- feat(windows): name VOpenKey AI everywhere, Esc hides the bar on macOS too, Windows UI test
- feat(windows): port suggestion bar, snippets, case list and AI assistant
- feat(macOS): add hover grace period to suggestion bar and bump to 3.7.7
- feat(macOS): fade suggestion bar under the pointer and bump to 3.7.6
- docs(marketing): polish 3.7.5 release notes wording
- chore(marketing): add privacy policy, release notes and store listing links
- chore(marketing): add store listing texts and refresh desktop screenshots
- chore(marketing): add screenshot capture notes and refresh AI assistant image
- chore(marketing): refresh desktop feature screenshots
- feat(macOS): handle ⌘W in settings and add feature screenshots
- chore: bump version to 3.7.5 (build 83)
- feat(macOS): confirm abbreviations on the suggestion bar before replacing
- feat(macOS): add auto-update from GitHub releases and fixed download link
- feat(macOS): add AI wait progress UI and Codex picture button
- feat(macOS): use Codex, Claude Code and Antigravity CLIs as the AI
- feat(macOS): add case bar and bump to v3.6.7
- refactor: complete VOpenKey AI rebrand, bump to 3.6.6
- feat: add diagnostic logging for typing issues
- fix: release v3.6.3 and correct mouse word restore
- feat(macOS): add case bar text conversion feature
- refactor: remove CaseBar feature and rebrand app to VOpenKey
- feat(macOS): add case conversion bar for selected text
- feat: release v3.5.7 build 69

##### VOpenKey 3.7.7 (build 85): (24/10/2026)
- feat(macOS): fade suggestion bar under the pointer and bump to 3.7.6
- docs(marketing): polish 3.7.5 release notes wording
- chore(marketing): add privacy policy, release notes and store listing links
- chore(marketing): add store listing texts and refresh desktop screenshots
- chore(marketing): add screenshot capture notes and refresh AI assistant image
- chore(marketing): refresh desktop feature screenshots
- feat(macOS): handle ⌘W in settings and add feature screenshots
- chore: bump version to 3.7.5 (build 83)
- feat(macOS): confirm abbreviations on the suggestion bar before replacing
- feat(macOS): add auto-update from GitHub releases and fixed download link
- feat(macOS): add AI wait progress UI and Codex picture button
- feat(macOS): use Codex, Claude Code and Antigravity CLIs as the AI
- feat(macOS): add case bar and bump to v3.6.7
- refactor: complete VOpenKey AI rebrand, bump to 3.6.6
- feat: add diagnostic logging for typing issues
- fix: release v3.6.3 and correct mouse word restore
- feat(macOS): add case bar text conversion feature
- refactor: remove CaseBar feature and rebrand app to VOpenKey
- feat(macOS): add case conversion bar for selected text
- feat: release v3.5.7 build 69

##### VOpenKey 3.7.6 (build 84): (24/10/2026)
- docs(marketing): polish 3.7.5 release notes wording
- chore(marketing): add privacy policy, release notes and store listing links
- chore(marketing): add store listing texts and refresh desktop screenshots
- chore(marketing): add screenshot capture notes and refresh AI assistant image
- chore(marketing): refresh desktop feature screenshots
- feat(macOS): handle ⌘W in settings and add feature screenshots
- chore: bump version to 3.7.5 (build 83)
- feat(macOS): confirm abbreviations on the suggestion bar before replacing
- feat(macOS): add auto-update from GitHub releases and fixed download link
- feat(macOS): add AI wait progress UI and Codex picture button
- feat(macOS): use Codex, Claude Code and Antigravity CLIs as the AI
- feat(macOS): add case bar and bump to v3.6.7
- refactor: complete VOpenKey AI rebrand, bump to 3.6.6
- feat: add diagnostic logging for typing issues
- fix: release v3.6.3 and correct mouse word restore
- feat(macOS): add case bar text conversion feature
- refactor: remove CaseBar feature and rebrand app to VOpenKey
- feat(macOS): add case conversion bar for selected text
- feat: release v3.5.7 build 69

##### VOpenKey 3.7.5 (build 83): (21/10/2026)
- feat(macOS): confirm abbreviations on the suggestion bar before replacing
- feat(macOS): add auto-update from GitHub releases and fixed download link
- feat(macOS): add AI wait progress UI and Codex picture button
- feat(macOS): use Codex, Claude Code and Antigravity CLIs as the AI
- feat(macOS): add case bar and bump to v3.6.7
- refactor: complete VOpenKey AI rebrand, bump to 3.6.6
- feat: add diagnostic logging for typing issues
- fix: release v3.6.3 and correct mouse word restore
- feat(macOS): add case bar text conversion feature
- refactor: remove CaseBar feature and rebrand app to VOpenKey
- feat(macOS): add case conversion bar for selected text
- feat: release v3.5.7 build 69

##### VOpenKey 3.7.4 (build 82): (19/10/2026)
- feat(macOS): use Codex, Claude Code and Antigravity CLIs as the AI
- feat(macOS): add case bar and bump to v3.6.7
- refactor: complete VOpenKey AI rebrand, bump to 3.6.6
- feat: add diagnostic logging for typing issues
- fix: release v3.6.3 and correct mouse word restore
- feat(macOS): add case bar text conversion feature
- refactor: remove CaseBar feature and rebrand app to VOpenKey
- feat(macOS): add case conversion bar for selected text
- feat: release v3.5.7 build 69

##### VOpenKey 3.7.3 (build 81): (19/10/2026)
- feat(macOS): use Codex, Claude Code and Antigravity CLIs as the AI
- feat(macOS): add case bar and bump to v3.6.7
- refactor: complete VOpenKey AI rebrand, bump to 3.6.6
- feat: add diagnostic logging for typing issues
- fix: release v3.6.3 and correct mouse word restore
- feat(macOS): add case bar text conversion feature
- refactor: remove CaseBar feature and rebrand app to VOpenKey
- feat(macOS): add case conversion bar for selected text
- feat: release v3.5.7 build 69

##### VOpenKey 3.7.2 (build 80): (19/10/2026)
- feat(macOS): use Codex, Claude Code and Antigravity CLIs as the AI
- feat(macOS): add case bar and bump to v3.6.7
- refactor: complete VOpenKey AI rebrand, bump to 3.6.6
- feat: add diagnostic logging for typing issues
- fix: release v3.6.3 and correct mouse word restore
- feat(macOS): add case bar text conversion feature
- refactor: remove CaseBar feature and rebrand app to VOpenKey
- feat(macOS): add case conversion bar for selected text
- feat: release v3.5.7 build 69

##### VOpenKey 3.7.1 (build 79): (19/10/2026)
- feat(macOS): use Codex, Claude Code and Antigravity CLIs as the AI
- feat(macOS): add case bar and bump to v3.6.7
- refactor: complete VOpenKey AI rebrand, bump to 3.6.6
- feat: add diagnostic logging for typing issues
- fix: release v3.6.3 and correct mouse word restore
- feat(macOS): add case bar text conversion feature
- refactor: remove CaseBar feature and rebrand app to VOpenKey
- feat(macOS): add case conversion bar for selected text
- feat: release v3.5.7 build 69

##### VOpenKey 3.7.0 (build 78): (19/10/2026)
- feat(macOS): use Codex, Claude Code and Antigravity CLIs as the AI
- feat(macOS): add case bar and bump to v3.6.7
- refactor: complete VOpenKey AI rebrand, bump to 3.6.6
- feat: add diagnostic logging for typing issues
- fix: release v3.6.3 and correct mouse word restore
- feat(macOS): add case bar text conversion feature
- refactor: remove CaseBar feature and rebrand app to VOpenKey
- feat(macOS): add case conversion bar for selected text
- feat: release v3.5.7 build 69

##### VOpenKey 3.6.7 (build 77): (18/10/2026)
- refactor: complete VOpenKey AI rebrand, bump to 3.6.6
- feat: add diagnostic logging for typing issues
- fix: release v3.6.3 and correct mouse word restore
- feat(macOS): add case bar text conversion feature
- refactor: remove CaseBar feature and rebrand app to VOpenKey
- feat(macOS): add case conversion bar for selected text
- feat: release v3.5.7 build 69

##### VOpenKey 3.6.6 (build 76): (16/10/2026)
- feat: add diagnostic logging for typing issues
- fix: release v3.6.3 and correct mouse word restore
- feat(macOS): add case bar text conversion feature
- refactor: remove CaseBar feature and rebrand app to VOpenKey
- feat(macOS): add case conversion bar for selected text
- feat: release v3.5.7 build 69

##### VOpenKey 3.6.5 (build 75): (16/10/2026)
- feat: add diagnostic logging for typing issues
- fix: release v3.6.3 and correct mouse word restore
- feat(macOS): add case bar text conversion feature
- refactor: remove CaseBar feature and rebrand app to VOpenKey
- feat(macOS): add case conversion bar for selected text
- feat: release v3.5.7 build 69

##### VOpenKey 3.6.4 (build 74): (16/10/2026)
- fix: release v3.6.3 and correct mouse word restore
- feat(macOS): add case bar text conversion feature
- refactor: remove CaseBar feature and rebrand app to VOpenKey
- feat(macOS): add case conversion bar for selected text
- feat: release v3.5.7 build 69

##### VOpenKey 3.6.3 (build 73): (15/10/2026)
- refactor: remove CaseBar feature and rebrand app to VOpenKey
- feat(macOS): add case conversion bar for selected text
- feat: release v3.5.7 build 69

##### VOpenKey 3.6.2 (build 72): (15/10/2026)
- refactor: remove CaseBar feature and rebrand app to VOpenKey
- feat(macOS): add case conversion bar for selected text
- feat: release v3.5.7 build 69

##### VOpenKey 3.6.1 (build 70): (15/10/2026)
- **Thanh chuyển chữ hoa/thường (Case Bar):** Khi chọn văn bản, hiển thị menu để đổi kiểu chữ: CHỮ HOA, Chữ Hoa Từ, camelCase, snake_case, kebab-case, v.v. Bật tự động theo lựa chọn chuột (double-click, drag, Shift+arrows, ⌘A), hoặc gọi bằng phím tắt ⌃⌥C; hỗ trợ Unicode (tiếng Việt, Hy Lạp, Thái, v.v.). Tính năng mặc định bật trong Cài đặt > Gợi ý.
- feat: release v3.5.7 build 69

##### VOpenKey 3.5.7 (build 69): (15/10/2026)
- Cập nhật phiên bản

##### VOpenKey 3.5.6 (build 68): (15/10/2026)
- fix(vi telex): correct dd→đ conversion logic
- feat: release v3.5.2 with local AI assistant and system improvements
- feat(macOS): add AI assistant and language detection features
- feat(engine): add vRestoreWord and fix engine bugs
- feat: release v3.2.1 with snippets and input source guard
- chore(release): publish VOpenKey 3.1.3 build 55
- chore(release): release v3.1.2 build 54
- feat(vi macros): add common Vietnamese chat abbreviations and fix bt mapping
- feat(macOS): add tab toggle, remembered apps, and macro presets

##### VOpenKey 3.5.5 (build 67): (15/10/2026)
- fix(vi telex): correct dd→đ conversion logic
- feat: release v3.5.2 with local AI assistant and system improvements
- feat(macOS): add AI assistant and language detection features
- feat(engine): add vRestoreWord and fix engine bugs
- feat: release v3.2.1 with snippets and input source guard
- chore(release): publish VOpenKey 3.1.3 build 55
- chore(release): release v3.1.2 build 54
- feat(vi macros): add common Vietnamese chat abbreviations and fix bt mapping
- feat(macOS): add tab toggle, remembered apps, and macro presets

##### VOpenKey 3.5.4 (build 66): (15/10/2026)
- feat: release v3.5.2 with local AI assistant and system improvements
- feat(macOS): add AI assistant and language detection features
- feat(engine): add vRestoreWord and fix engine bugs
- feat: release v3.2.1 with snippets and input source guard
- chore(release): publish VOpenKey 3.1.3 build 55
- chore(release): release v3.1.2 build 54
- feat(vi macros): add common Vietnamese chat abbreviations and fix bt mapping
- feat(macOS): add tab toggle, remembered apps, and macro presets

##### VOpenKey 3.5.3 (build 65): (15/10/2026)
- feat(macOS): add AI assistant and language detection features
- feat(engine): add vRestoreWord and fix engine bugs
- feat: release v3.2.1 with snippets and input source guard
- chore(release): publish VOpenKey 3.1.3 build 55
- chore(release): release v3.1.2 build 54
- feat(vi macros): add common Vietnamese chat abbreviations and fix bt mapping
- feat(macOS): add tab toggle, remembered apps, and macro presets

##### VOpenKey 3.5.2 (build 64): (15/10/2026)
- feat(macOS): add AI assistant and language detection features
- feat(engine): add vRestoreWord and fix engine bugs
- feat: release v3.2.1 with snippets and input source guard
- chore(release): publish VOpenKey 3.1.3 build 55
- chore(release): release v3.1.2 build 54
- feat(vi macros): add common Vietnamese chat abbreviations and fix bt mapping
- feat(macOS): add tab toggle, remembered apps, and macro presets

##### VOpenKey 3.5.1 (build 63): (15/10/2026)
- feat(macOS): add AI assistant and language detection features
- feat(engine): add vRestoreWord and fix engine bugs
- feat: release v3.2.1 with snippets and input source guard
- chore(release): publish VOpenKey 3.1.3 build 55
- chore(release): release v3.1.2 build 54
- feat(vi macros): add common Vietnamese chat abbreviations and fix bt mapping
- feat(macOS): add tab toggle, remembered apps, and macro presets

##### VOpenKey 3.5.0 (build 62): (15/10/2026)
- feat(macOS): add AI assistant and language detection features
- feat(engine): add vRestoreWord and fix engine bugs
- feat: release v3.2.1 with snippets and input source guard
- chore(release): publish VOpenKey 3.1.3 build 55
- chore(release): release v3.1.2 build 54
- feat(vi macros): add common Vietnamese chat abbreviations and fix bt mapping
- feat(macOS): add tab toggle, remembered apps, and macro presets

##### VOpenKey 3.4.1 (build 61): (15/10/2026)
- feat(macOS): Smart Language Detect nhận diện đoạn tiếng Anh khi đang gõ tiếng Việt và khôi phục nội dung tiếng Anh
- feat: release v3.2.1 with snippets and input source guard
- chore(release): publish VOpenKey 3.1.3 build 55
- chore(release): release v3.1.2 build 54
- feat(vi macros): add common Vietnamese chat abbreviations and fix bt mapping
- feat(macOS): add tab toggle, remembered apps, and macro presets

##### VOpenKey 3.4.0 (build 60): (15/10/2026)
- feat: release v3.2.1 with snippets and input source guard
- chore(release): publish VOpenKey 3.1.3 build 55
- chore(release): release v3.1.2 build 54
- feat(vi macros): add common Vietnamese chat abbreviations and fix bt mapping
- feat(macOS): add tab toggle, remembered apps, and macro presets

##### VOpenKey 3.3.1 (build 59): (14/10/2026)
- chore(release): publish VOpenKey 3.1.3 build 55
- chore(release): release v3.1.2 build 54
- feat(vi macros): add common Vietnamese chat abbreviations and fix bt mapping
- feat(macOS): add tab toggle, remembered apps, and macro presets

##### VOpenKey 3.3.0 (build 58): (14/10/2026)
- chore(release): publish VOpenKey 3.1.3 build 55
- chore(release): release v3.1.2 build 54
- feat(vi macros): add common Vietnamese chat abbreviations and fix bt mapping
- feat(macOS): add tab toggle, remembered apps, and macro presets

##### VOpenKey 3.2.1 (build 57): (14/10/2026)
- chore(release): publish VOpenKey 3.1.3 build 55
- chore(release): release v3.1.2 build 54
- feat(vi macros): add common Vietnamese chat abbreviations and fix bt mapping
- feat(macOS): add tab toggle, remembered apps, and macro presets

##### VOpenKey 3.2.0 (build 56): (14/10/2026)
- chore(release): publish VOpenKey 3.1.3 build 55
- chore(release): release v3.1.2 build 54
- feat(vi macros): add common Vietnamese chat abbreviations and fix bt mapping
- feat(macOS): add tab toggle, remembered apps, and macro presets

##### VOpenKey 3.1.3 (build 55): (14/10/2026)
- chore(release): release v3.1.2 build 54
- feat(vi macros): add common Vietnamese chat abbreviations and fix bt mapping
- feat(macOS): add tab toggle, remembered apps, and macro presets

##### VOpenKey 3.1.2 (build 54): (14/10/2026)
- feat(vi macros): add common Vietnamese chat abbreviations and fix bt mapping
- feat(macOS): add tab toggle, remembered apps, and macro presets

##### VOpenKey 3.1.1 (build 53): (14/10/2026)
- chore: release v3.0.0 of forked VOpenKey
- feat(macOS): release v3.0.0 with modern macOS UI and features
- chore(macOS ModernKey): delete unused PNG assets
- feat: add contextual word suggestion bar for macOS Vietnamese typing
- fix(status menu): match native layout for language menu checkmarks
- feat(macOS): add dynamic flag icons, fix menu and permission window UI
- feat(macOS): rebrand to VOpenKey and modernize the macOS UI
- feat(macos): add secure input support and event tap recovery
- Fix macOS UI and Spotlight composition
- feat: Enable multi-user support by allowing multiple instances of OpenKey for different mac users
- Fix "á" and "huỵch"
- [Win] Sửa thuật toán parse version cho an toàn hơn
- [Win] Thay hàm GetCurrentDirectory bằng hàm GetTempPath2
- Tạo MSBuild pipeline
- Xóa file OpenKey.aps
- Xử lý trường hợp thỉnh thoảng mất system tray icon
- Restore win32.h
- Code formatting
- Update UI
- Fix build errors
- Add allow other languages options to win32
- Add win32 ignore
- [Win] Reliably check caps lock for every key press
- Update gitignore
- Dvorak support
- reverse dev team name and min macos target
- Thêm checkbox, biến cho mode "tắt tiếng Việt khi bộ gõ hệ thống khác English". Thêm Carbon.Framework để chạy code phát hiện bộ gõ hệ thống.
- Không gõ tiếng Việt khi đang gõ Microsoft IME
- Add "Simple Telex 2"
- Create macOS_Build.md
- [Windows] Update theme for Windows 11
- Use gray icon by default.
- Resolve error Implicit declaration of function 'AXAPIEnabled' is invalid in C99
- optimize
- sync project
- chores: update homebrew's installation commands
- Support Telex entry on different keyboard layouts
- update version
- [macOS] correct sendkey.
- update version
- [mac] improve UI, feature
- [Win] Fix some issues on Windows
- improve spelling check
- update readme!
- [win] fix auto update
- [Win] update version 2.0.1
- [Win] support metro app 100%
- [macOS] update version 2.0.1 build 45
- update readme!
- update readme
- [macOS] update version 2.0.1 build 44
- [macOS] fix show icon on dock
- [macOS] update version 2.0.1
- Add a ton of new features
- [win] change UI, show Main control if OpenKey has already run when run again from exe file!
- [Windows] correct author's email
- [win] update version 2.0
- [Windows] fix UI
- new UI, fix some issue on Windows
- update version 1.6.5 for macOS
- [macOS] fix conflict with Adobe Photoshop and Illutrator
- update readme for Windows
- update readme!
- update readme!
- [Win] fix run on start up
- update windows version
- update engine
- [Win] fix `check spelling` doesn't save
- [mac] update version 1.6.2 build 40
- [mac] update version 1.6.2 build 39
- [macOS] update 1.6.2 build 38
- fix some issues
- [Windows] AutoUpdate
- version 1.6.2
- update version 1.6.2
- update smart switch
- auto capitalize when use macro (on/off)
- [Windows] Support Metro App
- update readme
- update correct var
- update version 1.6
- [Win] sync feature with macOS
- [macOS] fix issue 103. import/export macro data. quick consonant.
- [mac] sync engine code with [win] version
- [Win] fix some issues
- update version 1.5.2 build 35
- fix issue #100
- asking user for accessibility permission
- update readme
- update readme
- update version 1.5.1, build 34
- [macOS] fix crash issue #97
- update main readme
- update main readme
- [Win32] update UI, readme
- [Win32] Run as Admin (to typing Vietnamese in game, update same version with macOS.
- Compile with xcode 10.1 on macOS 10.13
- update readme
- update version 1.5 build 33
- add new features
- update UI
- Source code for Win32 application - Visual Studio 2017
- Source code for Win32 application - Visual Studio 2017
- cross platforms for macOS, Windows, Linux
- update readme
- update version 1.4.1 build 32
- fix main hot key when dont use hot key
- Fix hot key issue, don't has sound when use Smart Switch Key
- update version 1.4 (build 31)
- update ConvertTool
- update readme, delete image
- Add ConvertTool feature
- update readme
- update version for AutoUpdate
- Can edit previous word. Improve typing with VNI font, support 100% Unicode Compound for Apple's apps.
- update readme!
- update readme!
- Correct bundle path for Auto Update feature
- implement Auto Update feature
- prepare auto update feature
- update About dialog, changelog
- fix issue #85 #86
- improve macro table
- improve macro table (implement feature #65)
- improve mark performance. Fix issue #84, #83, #70
- update engine: build compatible with linux
- Update README.md - homebrew upgrade
- sorry, this is correct readme!
- update correct readme!
- update readme! - how to setup by homebrew

##### VOpenKey 3.1.0 (build 52): (14/10/2026)
- chore: release v3.0.0 of forked VOpenKey
- feat(macOS): release v3.0.0 with modern macOS UI and features
- chore(macOS ModernKey): delete unused PNG assets
- feat: add contextual word suggestion bar for macOS Vietnamese typing
- fix(status menu): match native layout for language menu checkmarks
- feat(macOS): add dynamic flag icons, fix menu and permission window UI
- feat(macOS): rebrand to VOpenKey and modernize the macOS UI
- feat(macos): add secure input support and event tap recovery
- Fix macOS UI and Spotlight composition
- feat: Enable multi-user support by allowing multiple instances of OpenKey for different mac users
- Fix "á" and "huỵch"
- [Win] Sửa thuật toán parse version cho an toàn hơn
- [Win] Thay hàm GetCurrentDirectory bằng hàm GetTempPath2
- Tạo MSBuild pipeline
- Xóa file OpenKey.aps
- Xử lý trường hợp thỉnh thoảng mất system tray icon
- Restore win32.h
- Code formatting
- Update UI
- Fix build errors
- Add allow other languages options to win32
- Add win32 ignore
- [Win] Reliably check caps lock for every key press
- Update gitignore
- Dvorak support
- reverse dev team name and min macos target
- Thêm checkbox, biến cho mode "tắt tiếng Việt khi bộ gõ hệ thống khác English". Thêm Carbon.Framework để chạy code phát hiện bộ gõ hệ thống.
- Không gõ tiếng Việt khi đang gõ Microsoft IME
- Add "Simple Telex 2"
- Create macOS_Build.md
- [Windows] Update theme for Windows 11
- Use gray icon by default.
- Resolve error Implicit declaration of function 'AXAPIEnabled' is invalid in C99
- optimize
- sync project
- chores: update homebrew's installation commands
- Support Telex entry on different keyboard layouts
- update version
- [macOS] correct sendkey.
- update version
- [mac] improve UI, feature
- [Win] Fix some issues on Windows
- improve spelling check
- update readme!
- [win] fix auto update
- [Win] update version 2.0.1
- [Win] support metro app 100%
- [macOS] update version 2.0.1 build 45
- update readme!
- update readme
- [macOS] update version 2.0.1 build 44
- [macOS] fix show icon on dock
- [macOS] update version 2.0.1
- Add a ton of new features
- [win] change UI, show Main control if OpenKey has already run when run again from exe file!
- [Windows] correct author's email
- [win] update version 2.0
- [Windows] fix UI
- new UI, fix some issue on Windows
- update version 1.6.5 for macOS
- [macOS] fix conflict with Adobe Photoshop and Illutrator
- update readme for Windows
- update readme!
- update readme!
- [Win] fix run on start up
- update windows version
- update engine
- [Win] fix `check spelling` doesn't save
- [mac] update version 1.6.2 build 40
- [mac] update version 1.6.2 build 39
- [macOS] update 1.6.2 build 38
- fix some issues
- [Windows] AutoUpdate
- version 1.6.2
- update version 1.6.2
- update smart switch
- auto capitalize when use macro (on/off)
- [Windows] Support Metro App
- update readme
- update correct var
- update version 1.6
- [Win] sync feature with macOS
- [macOS] fix issue 103. import/export macro data. quick consonant.
- [mac] sync engine code with [win] version
- [Win] fix some issues
- update version 1.5.2 build 35
- fix issue #100
- asking user for accessibility permission
- update readme
- update readme
- update version 1.5.1, build 34
- [macOS] fix crash issue #97
- update main readme
- update main readme
- [Win32] update UI, readme
- [Win32] Run as Admin (to typing Vietnamese in game, update same version with macOS.
- Compile with xcode 10.1 on macOS 10.13
- update readme
- update version 1.5 build 33
- add new features
- update UI
- Source code for Win32 application - Visual Studio 2017
- Source code for Win32 application - Visual Studio 2017
- cross platforms for macOS, Windows, Linux
- update readme
- update version 1.4.1 build 32
- fix main hot key when dont use hot key
- Fix hot key issue, don't has sound when use Smart Switch Key
- update version 1.4 (build 31)
- update ConvertTool
- update readme, delete image
- Add ConvertTool feature
- update readme
- update version for AutoUpdate
- Can edit previous word. Improve typing with VNI font, support 100% Unicode Compound for Apple's apps.
- update readme!
- update readme!
- Correct bundle path for Auto Update feature
- implement Auto Update feature
- prepare auto update feature
- update About dialog, changelog
- fix issue #85 #86
- improve macro table
- improve macro table (implement feature #65)
- improve mark performance. Fix issue #84, #83, #70
- update engine: build compatible with linux
- Update README.md - homebrew upgrade
- sorry, this is correct readme!
- update correct readme!
- update readme! - how to setup by homebrew

##### VOpenKey 3.0.1 (build 51): (14/10/2026)
- **Xử lý Secure Input trên macOS:** Khi ứng dụng nền bật Secure Input, nếu bộ gõ Vietnamese của macOS đã được bật, VOpenKey tạm chuyển sang bộ gõ đó và khôi phục bộ gõ trước khi Secure Input tắt (nếu người dùng chưa tự đổi bộ gõ). Không tự chuyển trong ứng dụng đang được sử dụng để tránh ảnh hưởng đến trường mật khẩu; trạng thái được hiển thị trong menu.
- **Hoàn thiện thanh gợi ý khi gõ:** Gợi ý từ theo ngữ cảnh, từ ghép và từ kế tiếp; có thể học từ cách gõ trên máy. Giữ `⌥` và bấm `1`–`5` để chọn; tùy chọn bật `Tab` cho gợi ý đầu tiên. Tính năng mặc định tắt.
- **Làm mới giao diện macOS:** Đồng bộ bố cục Cài đặt, menu trạng thái, cửa sổ gõ tắt và Chuyển mã theo phong cách macOS; biểu tượng thích ứng giao diện sáng/tối.
- **Menu trạng thái gọn hơn:** Bỏ các mục công cụ ít dùng, thêm mục bật/tắt nhanh thanh gợi ý; cấu hình phím tắt Chuyển mã nhanh trong Cài đặt > Gõ tắt.
- **Tùy chỉnh phím tắt:** Ghi phím tắt bằng cách nhấn tổ hợp phím, cảnh báo khi trùng với phím tắt khác.
- **Quản lý thiết lập theo ứng dụng:** Xem, sửa hoặc xóa chế độ gõ và bảng mã đã ghi nhớ cho từng ứng dụng.
- **Bộ gõ tắt mẫu:** Thêm các viết tắt tiếng Việt phổ biến mà không ghi đè mục gõ tắt hiện có.

##### VOpenKey 3.0.0 (build 50): (14/10/2026)
- Thanh gợi ý khi gõ theo phong cách macOS (chất liệu menu, bo góc đồng tâm, sáng/tối tự theo hệ thống), kiểu bảng ứng viên của bộ gõ Hán tự: hiện các từ có thể gõ tiếp ngay dưới từ đang gõ. Tab chọn từ đầu, ⌥1–⌥5 chọn từ khác; chọn xong tự thêm dấu cách và dự đoán từ kế tiếp. Mặc định tắt, bật trong Cài đặt > Gõ tắt.
- Engine gợi ý dùng chung cho mọi nền tảng (`engine/Suggest*.{h,cpp}`): từ điển là file text, đoán theo ngữ cảnh 2 từ trước (bigram/trigram), gõ không dấu vẫn ra từ có dấu, tự học từ cách gõ (lưu ở `~/Library/Application Support/VOpenKey/learned.txt`).
- Gợi ý từ ghép: gõ liền không dấu, ví dụ `thietke`, ra `thiết kế`; gõ dở như `thiet` ra `thiết kế`, `thiết bị`... Từ ghép viết `thiết_kế` trong file từ điển, hoặc viết cách bình thường dưới dòng `#!compounds`. Tìm cả bằng phím thô khi Telex đã đổi chữ trên màn hình (`hoso` ra `hồ sơ`).
- Phát hành bằng một lệnh: `scripts/release.sh patch` (hoặc `minor`, `major`, số cụ thể) tự nâng phiên bản ở mọi nơi, build, ký, notarize, đẩy lên GitHub Release, chờ bản Windows do GitHub Actions build, rồi mới báo bản mới trong `version.json`. Thêm `scripts/version.sh`.
- Windows: nâng phiên bản lên 3.0.0; kiểm tra bản mới và cập nhật trỏ về repo VOpenKey (`version.json`, `VOpenKey-<phiên bản>-Windows.zip` trong Release `v<phiên bản>`); thêm workflow `Release Windows` và hướng dẫn `RELEASING.md`. Thanh gợi ý khi gõ chưa có trên Windows.
- Biểu tượng: thay các ảnh PNG đen cũ trong cửa sổ Chuyển mã và Gõ tắt bằng SF Symbols của macOS (tự đổi màu theo giao diện sáng/tối); nút, ô chọn bảng mã và ô nhập dùng kiểu bo tròn chuẩn của macOS; "Chuyển mã" là nút mặc định.
- Sửa lỗi hàng trong Cài đặt có mô tả dài bị tràn ra ngoài thẻ; sửa công tắc con của "Thanh gợi ý" hiện Tắt khi mở Cài đặt trước khi bộ gợi ý khởi động.
- Cài đặt: khoảng cách các hàng, nhóm và tiêu đề thống nhất ở mọi tab (hàng cao tối thiểu 44 pt, đường kẻ thụt như System Settings, chú thích dưới nhóm); thêm nút xóa dữ liệu đã học.
- Kèm sẵn khoảng 36.000 từ ghép và 5.000 âm tiết từ [Wiktionary tiếng Việt](https://vi.wiktionary.org) (CC BY-SA 4.0, chỉ lấy tên mục từ), tạo bằng `scripts/fetch-wiktionary-dictionary.py`; ghi nguồn trong cửa sổ About và `engine/dictionaries/README.md`.
- Bổ sung từ điển bằng cách thả file `.txt` vào thư mục Dictionaries; `scripts/build-dictionary.py` tạo từ điển lớn từ văn bản tiếng Việt.

##### VOpenKey 2.1.0 (build 49): (13/10/2026)
VOpenKey là bản fork của OpenKey 2.0.4 do LSSoft phát triển.
- Đổi tên thành VOpenKey, bundle ID `vn.io.lssoft.vopenkey`. Lần đầu mở sẽ tự nhập cài đặt từ OpenKey gốc.
- Giao diện làm lại theo phong cách macOS: menu thanh trạng thái, cửa sổ Cài đặt (tab trên toolbar, nhóm tùy chọn, công tắc), About chuẩn của macOS ghi rõ LSSoft fork từ tác giả gốc.
- Cửa sổ cấp quyền khi mở lần đầu: bật công tắc Trợ năng và Giám sát đầu vào, app tự chạy tiếp, không cần mở lại.
- Xử lý Secure Input (ô mật khẩu, Secure Keyboard Entry): biểu tượng chuyển sang E khi app đang gõ giữ Secure Input; tự dùng bộ gõ Vietnamese của macOS khi app khác chạy nền giữ.
- Sửa lỗi OpenKey không gõ được nữa sau khi macOS tự tắt event tap.
- "Khởi động cùng macOS" dùng cơ chế mới của macOS (không cần helper).
- Kiểm tra bản mới trỏ về repo của VOpenKey, "Có" mở trang tải về; sửa lỗi nút kẹt ở "Đang kiểm tra..." khi mất mạng.
- Yêu cầu macOS 13 trở lên. Thêm `scripts/dev.sh` và `scripts/release.sh` (ký, notarize, đóng gói dmg, đăng GitHub Release).

##### OpenKey for Linux: (in development)

##### Version 1.2 RC5: (26/08/2019)
- Sửa lỗi không gõ được chữ "quởn".
- Không kiểm tra chính tả khi sử dụng dấu "[ ] { }".

##### Version 1.2 RC4: (24/08/2019)
- Bảng gõ tắt tiện lợi hơn, thêm tính năng Sửa từ.
- Cải thiện khả năng bỏ dấu, tốc độ nhanh hơn.
- Tự phục hồi dấu câu khi xóa ký tự (chữ “tuỳa” xóa “a” sẽ thành “tùy”,… )
- Sửa lỗi không gõ được từ “quét” khi bật chức năng tự phục hồi phím.
- Sửa lỗi ư và ơ khi gõ font Palatino trong MS Word.
- Sửa lỗi bảng mã VNI khi xóa ký tự, không thể gõ tiếng việt tiếp.

##### Version 1.2 RC3: (16/08/2019)
- Không gõ được "dui9, duoi96".
- Không gõ được "tuyps".

##### Version 1.2 RC2: (15/08/2019)
- Sửa lỗi không gõ được d i e u 9 6.
- Sửa lỗi không gõ tắt được khi dùng chế độ tiếng Anh với từ bắt đầu bằng.
- Sửa lỗi tự nhảy dấu khi gõ sai.
- Thêm thông tin phiên bản trong bảng giới thiệu.

##### Version 1.2 RC1: (13/08/2019)
- Chuyển chế độ thông minh: Bạn đang dùng chế độ gõ Tiếng Việt trên ứng dụng A, bạn chuyển qua ứng dụng B trước đó bạn dùng chế độ gõ Tiếng Anh, OpenKey sẽ tự động chuyển qua chế độ gõ Tiếng Anh cho bạn, khi bạn quay lại ứng dụng A, OpenKey tất nhiên sẽ chuyển lại chế độ gõ tiếng Việt, rất cơ động.
- Viết Hoa chữ cái đầu câu: Khi gõ văn bản dài, đôi khi bạn quên ghi hoa chữ cái đầu câu khi kết thúc một câu hoặc khi xuống hàng, tính năng này sẽ tự ghi hoa chữ cái đầu câu cho bạn, thật tuyệt vời.
Khôi phục phím với từ sai: hỗ trợ thêm các dấu ngắt câu như dấu chấm, phẩy,...
Sửa vài lỗi nho nhỏ khác.

##### Version 1.1 RC: (12/08/2019)
- Chế độ “Gửi từng phím”: OpenKey bản mới (1.1) mặc định dùng kỹ thuật mới gửi dữ liệu 1 lần thay vì gửi nhiều lần cho chuỗi ký tự, nên nếu có ứng dụng nào không tương thích, hãy bật tính năng này lên, mặc định thì nên tắt vì kỹ thuật mới sẽ chạy nhanh hơn.
- Phục hồi phím với từ sai.
- Nâng cao khả năng check chính tả.
- Sửa lỗi thanh địa chỉ trình duyệt (on/off).
- Bỏ tính năng "cho phép bỏ dấu tự do".
- Gõ tắt: bao gồm bật/tắt, bảng soạn các từ gõ tắt, hỗ trợ ký tự bất kỳ, bảng mã bất kỳ. Khi soạn thảo các từ gõ tắt, bạn phải nhập ở bảng mã Unicode dựng sẵn.
- Gõ tắt ngay khi trong chế độ gõ tiếng Anh (on/off).
- Sửa lỗi trên một số phần mềm.

##### Version 1.0.20: (06/08/2019)
- Sửa lỗi phím tắt chuyển chế độ, phím tắt của ứng dụng khác vẫn hoạt động nếu bị trùng.
- Cho phép gõ “Đ” ngay sau phụ âm.
- Không hiện Icon trên thanh Dock mục recent app.
- Sửa lỗi “oăc” ra “ooạc” trong kiểu gõ VNI.
- Sửa vài lỗi nhỏ xíu khác.

##### Version 1.0.19: (04/08/2019)
- Sửa lỗi không gõ được chữ “gì” khi dùng bỏ dấu kiểu cũ.
- Sửa lỗi không gõ được Unicode tổ hợp trên ứng dụng Stickies.
- Sửa lỗi gõ các âm "oong, ooc".

##### Version 1.0.18: (01/08/2019)
- Không sử dụng w -> ư trong Simple Telex.
- Bật tắt kêu beep khi chuyển chế độ.
- Thêm phím chuyển Shift, giờ có thể sử dụng Ctrl + Shift hoặc Command + Shift.
- Sửa vài lỗi khác.
- Hỗ trợ cho macOS bản cũ.

##### Version 1.0.17: (31/07/2019)
- Add Simple Telex mode.
- Black/White icon on menu bar.
- Space and back key improved.
- Modern orthography.
- Custom switch key.
- Quick telex (cc=ch, gg=gi, kk=kh, nn=ng, qq=qu, pp=ph, tt=th).
- Support TextWrangler.

##### Version 1.0.14: (09/04/2019)
- Add case "uýt".
- Improve typing English in Vietnamese mode.

##### Version 1.0.11: (27/02/2019)
- Add case "chú thòong", "gòong".

##### Version 1.0.10: (26/02/2019)
- Fix case "duocd".

##### Version 1.0.9: (22/02/2019)
- Fix incorrect word when switch language without pressing Space key.

##### Version 1.0.8: (19/02/2019)
- Switch key: Control + Command + Space  --> Control + Z

##### Version 1.0.7: (15/02/2019)
- Fix case "duongd".
- Fix end consonant "t".

##### Version 1.0.6: (15/02/2019)
- Fix case "quatw".

##### Version 1.0.5: (13/02/2019)
- Spelling enhanced.
- Correct 1x menu icon.

##### Version 1.0.3: (11/02/2019)
- Fix auto correct on Chrome.

##### Version 1.0: (11/02/2019)
- First release.



# OpenKey lịch sử

##### Version 1.0.17: (31/07/2019)
- Thêm chế độ Simple Telex.
- Icon trắng đen trên menu bar.
- Lỡ bấm phím Space, xoá space vẫn có thể bỏ dấu.
- Bỏ dấu kiểu cũ/mới: òa, úy | oà, uý.
- Tuỳ chọn phím chuyển.
- Gõ nhanh (cc=ch, gg=gi, kk=kh, nn=ng, qq=qu, pp=ph, tt=th).
- Hỗ trợ TextWrangler.

##### Version 1.0.11: (27/02/2019)
- Thêm trường hợp "chú thòong", "gòong".

##### Version 1.0.10: (26/02/2019)
- Sửa lỗi "duocd".

##### Version 1.0.9: (22/02/2019)
- Sửa lỗi từ sai khi đổi chế độ mà không bấm phím Space.

##### Version 1.0.8: (19/02/2019)
- Phím chuyển: Control + Command + Space  --> Control + Z

##### Version 1.0.7: (15/02/2019)
- Sửa lỗi "duongd".
- Sửa lỗi phụ âm cuối "t".

##### Version 1.0.6: (15/02/2019)
- Sửa lỗi "quatw".

##### Version 1.0.5: (13/02/2019)
- Nâng cao chính tả.
- Sửa icon cho màn hình non-retina.

##### Version 1.0.3: (11/02/2019)
- Sửa lỗi thanh địa chỉ trên Chrome.

##### Version 1.0: (11/02/2019)
- Phát hành lần đầu.

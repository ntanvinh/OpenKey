//
//  LoginItem.h
//  VOpenKey
//
//  "Khởi động cùng macOS": opening the app when the person logs in.
//  macOS 13 and later: SMAppService.mainAppService, the app itself is the login item (System Settings > General > Login Items).
//  macOS 12 has no SMAppService, and the old LSSharedFileList call is gone from the SDK: there a LaunchAgent in ~/Library/LaunchAgents
//  runs `/usr/bin/open <the app>` at login. After the person moves to macOS 13 that file is removed again, SMAppService takes over.
//

#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

/// Turns opening at login on or off. Called on every refresh of the settings: talks to macOS (or writes the file) only when something changes.
void VOKSetOpenAtLogin(BOOL on);

/// ~/Library/LaunchAgents/<bundle id>.login.plist, the file used on macOS 12.
NSString* VOKLaunchAgentPath(NSString* launchAgentsFolder, NSString* bundleIdentifier);

/// What the LaunchAgent file holds for the app at appPath.
NSDictionary* VOKLaunchAgentContents(NSString* bundleIdentifier, NSString* appPath);

/// Brings the file at plistPath in line: written (only when its contents differ) when on, removed when off. A copy of the app that
/// macOS runs from a temporary place (App Translocation, a disk image) is never written into it: that path is gone after the next start.
/// Returns YES when the file was written or removed.
BOOL VOKSyncLaunchAgent(NSString* plistPath, NSString* bundleIdentifier, NSString* appPath, BOOL on);

NS_ASSUME_NONNULL_END

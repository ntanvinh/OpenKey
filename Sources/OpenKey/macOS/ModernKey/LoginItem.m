//
//  LoginItem.m
//  VOpenKey
//

#import "LoginItem.h"
#import <ServiceManagement/ServiceManagement.h>
#import "AppInfo.h"

NSString* VOKLaunchAgentPath(NSString* launchAgentsFolder, NSString* bundleIdentifier) {
    return [launchAgentsFolder stringByAppendingPathComponent:[bundleIdentifier stringByAppendingString:@".login.plist"]];
}

NSDictionary* VOKLaunchAgentContents(NSString* bundleIdentifier, NSString* appPath) {
    return @{
        @"Label": [bundleIdentifier stringByAppendingString:@".login"],
        @"ProgramArguments": @[@"/usr/bin/open", appPath],
        @"RunAtLoad": @YES,
        @"LimitLoadToSessionType": @"Aqua",     //only the graphical login, not ssh
        @"ProcessType": @"Interactive",
    };
}

static BOOL IsTemporaryLocation(NSString* appPath) {
    return [appPath containsString:@"/AppTranslocation/"] || [appPath hasPrefix:@"/Volumes/"];
}

BOOL VOKSyncLaunchAgent(NSString* plistPath, NSString* bundleIdentifier, NSString* appPath, BOOL on) {
    NSFileManager* files = [NSFileManager defaultManager];
    if (!on) {
        if (![files fileExistsAtPath:plistPath])
            return NO;
        NSError* error = nil;
        if (![files removeItemAtPath:plistPath error:&error]) {
            NSLog(@"Could not remove %@: %@", plistPath, error);
            return NO;
        }
        return YES;
    }
    if (IsTemporaryLocation(appPath)) {
        NSLog(@"%@ runs from %@, not added to the login items", VOK_APP_NAME, appPath);
        return NO;
    }
    NSDictionary* wanted = VOKLaunchAgentContents(bundleIdentifier, appPath);
    if ([[NSDictionary dictionaryWithContentsOfFile:plistPath] isEqualToDictionary:wanted])
        return NO;
    NSError* error = nil;
    if (![files createDirectoryAtPath:[plistPath stringByDeletingLastPathComponent] withIntermediateDirectories:YES attributes:nil error:&error]) {
        NSLog(@"Could not create %@: %@", [plistPath stringByDeletingLastPathComponent], error);
        return NO;
    }
    if (![wanted writeToURL:[NSURL fileURLWithPath:plistPath] error:&error]) {
        NSLog(@"Could not write %@: %@", plistPath, error);
        return NO;
    }
    return YES;
}

void VOKSetOpenAtLogin(BOOL on) {
    NSString* bundleIdentifier = [NSBundle mainBundle].bundleIdentifier ?: @"vn.io.lssoft.vopenkey";
    NSString* agentsFolder = [NSHomeDirectory() stringByAppendingPathComponent:@"Library/LaunchAgents"];
    NSString* plistPath = VOKLaunchAgentPath(agentsFolder, bundleIdentifier);
    if (@available(macOS 13.0, *)) {
        //the file of macOS 12, left behind when the person updated macOS: SMAppService does the job now, two would open the app twice
        VOKSyncLaunchAgent(plistPath, bundleIdentifier, [NSBundle mainBundle].bundlePath, NO);
        SMAppService* service = [SMAppService mainAppService];
        NSError* error = nil;
        if (on && service.status != SMAppServiceStatusEnabled && service.status != SMAppServiceStatusRequiresApproval) {
            if (![service registerAndReturnError:&error])
                NSLog(@"Could not add %@ to the login items: %@", VOK_APP_NAME, error);
        } else if (!on && (service.status == SMAppServiceStatusEnabled || service.status == SMAppServiceStatusRequiresApproval)) {
            if (![service unregisterAndReturnError:&error])
                NSLog(@"Could not remove %@ from the login items: %@", VOK_APP_NAME, error);
        }
    } else {
        VOKSyncLaunchAgent(plistPath, bundleIdentifier, [NSBundle mainBundle].bundlePath, on);
    }
}

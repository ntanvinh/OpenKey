//
//  login_item_test.m
//  The LaunchAgent that opens the app at login on macOS 12 (LoginItem.m): what the file holds, that it is written only when it changes,
//  removed when turned off, and never written for a copy run from a temporary place. Run with run-login-item-test.sh.
//  Works in a temporary folder only: ~/Library/LaunchAgents of the person is not touched, and launchd is never asked to load anything.
//
#import <Foundation/Foundation.h>
#import "LoginItem.h"

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { failures++; printf("FAIL line %d: %s\n", __LINE__, #cond); } } while (0)

int main(void) {
    @autoreleasepool {
        NSString* folder = [NSTemporaryDirectory() stringByAppendingPathComponent:[NSUUID UUID].UUIDString];
        NSString* agents = [folder stringByAppendingPathComponent:@"Library/LaunchAgents"];      //does not exist yet: it is created
        NSString* bundleId = @"vn.io.lssoft.vopenkey.test";
        NSString* app = @"/Users/someone/Applications/VOpenKey AI.app";
        NSString* plist = VOKLaunchAgentPath(agents, bundleId);
        CHECK([plist isEqualToString:[agents stringByAppendingPathComponent:@"vn.io.lssoft.vopenkey.test.login.plist"]]);

        NSDictionary* contents = VOKLaunchAgentContents(bundleId, app);
        CHECK([contents[@"Label"] isEqualToString:@"vn.io.lssoft.vopenkey.test.login"]);
        CHECK([contents[@"ProgramArguments"] isEqualToArray:(@[@"/usr/bin/open", app])]);     //the space in the name stays one argument
        CHECK([contents[@"RunAtLoad"] boolValue]);
        CHECK([contents[@"LimitLoadToSessionType"] isEqualToString:@"Aqua"]);

        //off with no file: nothing to do
        CHECK(!VOKSyncLaunchAgent(plist, bundleId, app, NO));
        //on: written, readable by launchd as a property list
        CHECK(VOKSyncLaunchAgent(plist, bundleId, app, YES));
        CHECK([[NSDictionary dictionaryWithContentsOfFile:plist] isEqualToDictionary:contents]);
        NSData* data = [NSData dataWithContentsOfFile:plist];
        CHECK([NSPropertyListSerialization propertyListWithData:data options:0 format:NULL error:NULL] != nil);
        //on again (every refresh of the settings): the file is not touched
        NSDate* written = [[NSFileManager defaultManager] attributesOfItemAtPath:plist error:NULL].fileModificationDate;
        CHECK(!VOKSyncLaunchAgent(plist, bundleId, app, YES));
        CHECK([[[NSFileManager defaultManager] attributesOfItemAtPath:plist error:NULL].fileModificationDate isEqualToDate:written]);
        //the app was moved: the path in the file follows it
        NSString* moved = @"/Applications/VOpenKey AI.app";
        CHECK(VOKSyncLaunchAgent(plist, bundleId, moved, YES));
        CHECK([[NSDictionary dictionaryWithContentsOfFile:plist][@"ProgramArguments"] isEqualToArray:(@[@"/usr/bin/open", moved])]);
        //a copy run from the disk image or translocated by Gatekeeper: the file keeps the installed copy
        CHECK(!VOKSyncLaunchAgent(plist, bundleId, @"/Volumes/VOpenKey AI 3.7.35/VOpenKey AI.app", YES));
        CHECK(!VOKSyncLaunchAgent(plist, bundleId, @"/private/var/folders/x/AppTranslocation/ABC/d/VOpenKey AI.app", YES));
        CHECK([[NSDictionary dictionaryWithContentsOfFile:plist][@"ProgramArguments"] isEqualToArray:(@[@"/usr/bin/open", moved])]);
        //off: removed
        CHECK(VOKSyncLaunchAgent(plist, bundleId, moved, NO));
        CHECK(![[NSFileManager defaultManager] fileExistsAtPath:plist]);
        //a translocated copy turning it off still removes it
        CHECK(VOKSyncLaunchAgent(plist, bundleId, moved, YES));
        CHECK(VOKSyncLaunchAgent(plist, bundleId, @"/Volumes/X/VOpenKey AI.app", NO));
        CHECK(![[NSFileManager defaultManager] fileExistsAtPath:plist]);

        [[NSFileManager defaultManager] removeItemAtPath:folder error:NULL];
    }
    printf(failures == 0 ? "ALL OK\n" : "FAILED: %d\n", failures);
    return failures == 0 ? 0 : 1;
}

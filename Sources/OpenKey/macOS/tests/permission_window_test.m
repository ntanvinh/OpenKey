//
//  permission_window_test.m
//  The first window (PermissionWindowController) and AppPermissions: Accessibility is the only permission the keyboard hook waits
//  for. Input Monitoring is never asked for and never waited on (on macOS 12 its switch did not turn on in the running app, and the
//  keyboard never started). Run with run-permission-window-test.sh.
//
//  macOS is a stand-in: AXIsProcessTrusted and CGPreflightListenEventAccess are replaced (-D) and OpenKeyManager is faked, nothing
//  is asked of the system, no System Settings pane is opened. The window is never ordered front: it is drawn into a picture only.
//
//   permission_window_test [folder for pictures]
//
#import <Cocoa/Cocoa.h>
#import "PermissionWindowController.h"
#import "AppPermissions.h"
#import "OpenKeyManager.h"

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { failures++; printf("FAIL line %d: %s\n", __LINE__, #cond); } } while (0)

static BOOL fakeTrusted;
static int listenAsked;
Boolean FakeTrusted(void) { return fakeTrusted; }
bool FakeListen(void) { listenAsked++; return false; }   //never granted: nothing may depend on it
bool FakeListenRequest(void) { listenAsked++; return false; }

static BOOL tapStarts;
static int tapCalls;
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wincomplete-implementation"   //only what the window calls
@implementation OpenKeyManager
+(BOOL)initEventTap { tapCalls++; return tapStarts; }
+(BOOL)isInited { return NO; }
@end
#pragma clang diagnostic pop

@interface PermissionWindowController (Testing)
-(void)refresh;
@end

static NSArray<NSView*>* AllViews(NSView* root) {
    NSMutableArray* all = [NSMutableArray arrayWithObject:root];
    for (NSView* child in root.subviews)
        [all addObjectsFromArray:AllViews(child)];
    return all;
}

static NSString* AllText(NSWindow* window) {
    NSMutableString* text = [NSMutableString string];
    for (NSView* view in AllViews(window.contentView)) {
        if ([view isKindOfClass:[NSTextField class]])
            [text appendFormat:@"%@\n", ((NSTextField*)view).stringValue];
    }
    return text;
}

static NSArray<NSSwitch*>* Switches(NSWindow* window) {
    return (NSArray<NSSwitch*>*)[AllViews(window.contentView) filteredArrayUsingPredicate:[NSPredicate predicateWithBlock:^BOOL(id view, id bindings) {
        return [view isKindOfClass:[NSSwitch class]];
    }]];
}

static NSButton* ButtonTitled(NSWindow* window, NSString* title) {
    for (NSView* view in AllViews(window.contentView)) {
        if ([view isKindOfClass:[NSButton class]] && ![view isKindOfClass:[NSSwitch class]] && [((NSButton*)view).title isEqualToString:title])
            return (NSButton*)view;
    }
    return nil;
}

static void Save(NSWindow* window, NSAppearanceName appearance, NSString* path) {
    window.appearance = [NSAppearance appearanceNamed:appearance];
    NSView* view = window.contentView.superview ?: window.contentView;
    [view layoutSubtreeIfNeeded];
    NSBitmapImageRep* rep = [view bitmapImageRepForCachingDisplayInRect:view.bounds];
    [view cacheDisplayInRect:view.bounds toBitmapImageRep:rep];
    NSBitmapImageRep* out = [[NSBitmapImageRep alloc] initWithBitmapDataPlanes:NULL pixelsWide:rep.pixelsWide pixelsHigh:rep.pixelsHigh
                                                                bitsPerSample:8 samplesPerPixel:4 hasAlpha:YES isPlanar:NO
                                                               colorSpaceName:NSCalibratedRGBColorSpace bytesPerRow:0 bitsPerPixel:0];
    out.size = rep.size;
    [NSGraphicsContext saveGraphicsState];
    [NSGraphicsContext setCurrentContext:[NSGraphicsContext graphicsContextWithBitmapImageRep:out]];
    [appearance isEqualToString:NSAppearanceNameDarkAqua] ? [[NSColor colorWithWhite:0.17 alpha:1] setFill] : [[NSColor colorWithWhite:0.93 alpha:1] setFill];
    NSRectFill(NSMakeRect(0, 0, rep.size.width, rep.size.height));   //no vibrancy in a picture: a plain window colour under it
    [rep drawInRect:NSMakeRect(0, 0, rep.size.width, rep.size.height)];
    [NSGraphicsContext restoreGraphicsState];
    [[out representationUsingType:NSBitmapImageFileTypePNG properties:@{}] writeToFile:path atomically:YES];
}

int main(int argc, const char* argv[]) {
    @autoreleasepool {
        [NSApplication sharedApplication];
        [NSApp setActivationPolicy:NSApplicationActivationPolicyProhibited];

        //AppPermissions: Accessibility alone decides
        fakeTrusted = NO;
        CHECK(![AppPermissions allGranted]);
        fakeTrusted = YES;
        CHECK([AppPermissions allGranted]);
        CHECK(listenAsked == 0);

        //the window, Accessibility missing: one switch, off, waiting for it; the keyboard hook is not tried
        fakeTrusted = NO;
        tapStarts = YES;
        __block int ready = 0;
        PermissionWindowController* controller = [[PermissionWindowController alloc] initWithReadyHandler:^{ ready++; }];
        NSWindow* window = controller.window;
        [window setFrameOrigin:NSMakePoint(-20000, -20000)];
        [controller refresh];
        NSString* text = AllText(window);
        CHECK(Switches(window).count == 1);
        CHECK(Switches(window).firstObject.state == NSControlStateValueOff);
        CHECK([text containsString:@"Trợ năng"]);
        CHECK([text containsString:@"1 quyền"]);
        CHECK(![text containsString:@"Giám sát đầu vào"]);
        CHECK(![text containsString:@"Input Monitoring"]);
        CHECK([text containsString:@"Còn thiếu quyền Trợ năng"]);
        CHECK(tapCalls == 0);
        CHECK(ready == 0);
        if (argc > 1) {
            NSString* dir = [NSString stringWithUTF8String:argv[1]];
            Save(window, NSAppearanceNameAqua, [dir stringByAppendingPathComponent:@"permission-missing-light.png"]);
            Save(window, NSAppearanceNameDarkAqua, [dir stringByAppendingPathComponent:@"permission-missing-dark.png"]);
        }

        //Accessibility turned on (Input Monitoring still not granted): the keyboard starts at once
        fakeTrusted = YES;
        [controller refresh];
        text = AllText(window);
        CHECK(Switches(window).firstObject.state == NSControlStateValueOn);
        CHECK(tapCalls == 1);
        CHECK(ready == 1);
        CHECK([text containsString:@"Đã sẵn sàng"]);
        CHECK(ButtonTitled(window, @"Xong").enabled);
        CHECK(listenAsked == 0);
        if (argc > 1)
            Save(window, NSAppearanceNameAqua, [[NSString stringWithUTF8String:argv[1]] stringByAppendingPathComponent:@"permission-ready-light.png"]);
        [window close];
    }
    printf(failures == 0 ? "ALL OK\n" : "FAILED: %d\n", failures);
    return failures == 0 ? 0 : 1;
}

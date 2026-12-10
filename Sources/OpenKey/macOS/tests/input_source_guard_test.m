//
//  Tests of InputSourceGuard: macOS is kept on ABC while VOpenKey AI types Vietnamese, but never while secure input is on (VOpenKey AI
//  sees no key then, so macOS' Vietnamese input source is what types Vietnamese, picked by SecureInputMonitor or by the person), and it
//  looks again once secure input is released.
//
//  InputSourceGuard.m is compiled with the input source functions of macOS replaced by fakes (the real input source of the Mac is never
//  touched) and with a stand-in SecureInputMonitor. Run with run-input-source-guard-test.sh.
//

#import <Cocoa/Cocoa.h>
#import <Carbon/Carbon.h>
#import "InputSourceGuard.h"
#import "SecureInputMonitor.h"
#import "Diagnostics.h"

static NSString* const kABC = @"com.apple.keylayout.ABC";
static NSString* const kTelex = @"com.apple.inputmethod.VietnameseIM.VietnameseSimpleTelex";
static NSString* fakeSelectedSource = @"com.apple.keylayout.ABC";
static int fakeSelections;
static NSDictionary* FakeSource(NSString* identifier) {
    BOOL layout = [identifier hasPrefix:@"com.apple.keylayout."];
    return @{(__bridge NSString*)kTISPropertyInputSourceID: identifier,
             (__bridge NSString*)kTISPropertyInputSourceType: (__bridge NSString*)(layout ? kTISTypeKeyboardLayout : kTISTypeKeyboardInputMode),
             (__bridge NSString*)kTISPropertyInputSourceIsSelectCapable: @YES,
             (__bridge NSString*)kTISPropertyInputSourceLanguages: layout ? @[@"en"] : @[@"vi"]};
}
TISInputSourceRef FakeCurrentSource(void) { return (TISInputSourceRef)CFBridgingRetain(FakeSource(fakeSelectedSource)); }
CFArrayRef FakeSourceList(CFDictionaryRef filter, Boolean includeAllInstalled) {
    NSString* identifier = ((__bridge NSDictionary*)filter)[(__bridge NSString*)kTISPropertyInputSourceID];
    return (CFArrayRef)CFBridgingRetain(identifier != nil ? @[FakeSource(identifier)] : @[]);
}
CFArrayRef FakeASCIIList(void) { return (CFArrayRef)CFBridgingRetain(@[FakeSource(kABC)]); }
OSStatus FakeSelectSource(TISInputSourceRef source) {
    fakeSelections++;
    fakeSelectedSource = ((__bridge NSDictionary*)source)[(__bridge NSString*)kTISPropertyInputSourceID];
    return noErr;
}
void* FakeSourceProperty(TISInputSourceRef source, CFStringRef key) {
    return (__bridge void*)((__bridge NSDictionary*)source)[(__bridge NSString*)key];
}

int vLanguage = 1;
int vDiagnostics = 0;
void RequestNewSession(void) {}

//what SecureInputMonitor says, set by the test
static BOOL fakeSecureOn, fakeFallback;
NSString* const SecureInputMonitorDidChangeNotification = @"SecureInputMonitorDidChangeNotification";
#pragma clang diagnostic ignored "-Wincomplete-implementation"
@implementation SecureInputMonitor
+(BOOL)isFallbackActive { return fakeFallback; }
+(BOOL)isSecureInputOn { return fakeSecureOn; }
@end
@implementation VOKDiagnostics
+(void)log:(NSString*)category message:(NSString*)message {}
+(NSString*)currentInputSourceID { return fakeSelectedSource; }
@end

static int failures;
#define CHECK(...) do { if (!(__VA_ARGS__)) { printf("FAIL line %d: %s\n", __LINE__, #__VA_ARGS__); failures++; } } while (0)

static void Post(void) {
    [[NSNotificationCenter defaultCenter] postNotificationName:SecureInputMonitorDidChangeNotification object:nil];
}

int main(void) {
    @autoreleasepool {
        [[NSUserDefaults standardUserDefaults] removeObjectForKey:@"ForceABCWhenVietnamese"];
        [InputSourceGuard start];
        CHECK(vForceABC == 1);

        //no secure input: macOS' Telex next to VOpenKey AI's would convert every letter twice, so back to ABC
        fakeSelectedSource = kTelex;
        CHECK([InputSourceGuard enforce]);
        CHECK([fakeSelectedSource isEqualToString:kABC] && fakeSelections == 1);

        //secure input on (2026-12-10, measured in the owner's log: the person picked Simple Telex to type at all and was sent back to
        //ABC 10 ms later): left alone, whether SecureInputMonitor picked it or the person did
        fakeSecureOn = YES;
        fakeSelectedSource = kTelex;
        CHECK(![InputSourceGuard enforce]);
        Post();                                                                 //(a change while it stays on)
        CHECK([fakeSelectedSource isEqualToString:kTelex] && fakeSelections == 1);
        fakeFallback = YES;
        CHECK(![InputSourceGuard enforce]);
        CHECK([fakeSelectedSource isEqualToString:kTelex] && fakeSelections == 1);

        //released: looked at again at once, without waiting for the next change of input source
        fakeFallback = NO;
        fakeSecureOn = NO;
        Post();
        CHECK([fakeSelectedSource isEqualToString:kABC] && fakeSelections == 2);

        //VOpenKey AI in English: macOS' Telex is what the person wants
        vLanguage = 0;
        fakeSelectedSource = kTelex;
        Post();
        CHECK(![InputSourceGuard enforce]);
        CHECK([fakeSelectedSource isEqualToString:kTelex] && fakeSelections == 2);

        [[NSUserDefaults standardUserDefaults] removeObjectForKey:@"ForceABCWhenVietnamese"];
        printf(failures == 0 ? "input_source_guard_test: ALL OK\n" : "input_source_guard_test: %d FAILED\n", failures);
    }
    return failures == 0 ? 0 : 1;
}

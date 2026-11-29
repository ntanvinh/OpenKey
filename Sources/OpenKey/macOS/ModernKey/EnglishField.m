//
//  EnglishField.m
//  VOpenKey
//

#import "EnglishField.h"
#import <ApplicationServices/ApplicationServices.h>

extern int vLanguage;
//OpenKey.mm: changes the language like Smart Switch Key does on an application change, without remembering it for the app
extern void SetLanguageQuietly(int language);

//The DOM ids of the fields where only English is typed (VAir Browser: ADDRESS_FIELD_ID in its AddressBar.tsx)
static NSSet<NSString*>* EnglishFieldIds(void) {
    static NSSet* ids;
    static dispatch_once_t once;
    dispatch_once(&once, ^{ ids = [NSSet setWithArray:@[@"vair-address"]]; });
    return ids;
}

//VAir Browser installed, and the Electron app its development build runs in
static NSSet<NSString*>* WatchedApplications(void) {
    static NSSet* apps;
    static dispatch_once_t once;
    dispatch_once(&once, ^{ apps = [NSSet setWithArray:@[@"vn.io.lssoft.vairbrowser", @"com.github.Electron"]]; });
    return apps;
}

//The state is the main thread's; every Accessibility message goes through Queue(): an application may be slow to answer.
static AXObserverRef sObserver;
static AXUIElementRef sApplication;
//Typing Vietnamese was switched off by an English field, and is to come back when the field loses the keyboard
static BOOL sSwitched;
//Changes with the front application, so an answer about the previous one is not acted on
static uint64_t sGeneration;

static dispatch_queue_t Queue(void) {
    static dispatch_queue_t queue;
    static dispatch_once_t once;
    dispatch_once(&once, ^{ queue = dispatch_queue_create("vn.io.lssoft.vopenkey.english-field", DISPATCH_QUEUE_SERIAL); });
    return queue;
}

static NSString* StringAttribute(AXUIElementRef element, CFStringRef attribute) {
    CFTypeRef value = NULL;
    NSString* text = nil;
    if (AXUIElementCopyAttributeValue(element, attribute, &value) == kAXErrorSuccess && value != NULL &&
        CFGetTypeID(value) == CFStringGetTypeID())
        text = [(__bridge NSString*)value copy];
    if (value != NULL)
        CFRelease(value);
    return text;
}

//Main thread. YES: the focused field is an English field; NO: it is not (or there is none).
static void Apply(BOOL english) {
    if (english) {
        if (vLanguage == 1) {
            SetLanguageQuietly(0);
            sSwitched = YES;
        }
        return;
    }
    if (!sSwitched)
        return;
    sSwitched = NO;
    //still English: give Vietnamese back. Vietnamese already: the person switched it back themselves, nothing to do.
    if (vLanguage == 0)
        SetLanguageQuietly(1);
}

//On Queue(): asks what the element is, then acts on the main thread unless the front application changed meanwhile
static void Judge(AXUIElementRef element, uint64_t generation) {
    AXUIElementSetMessagingTimeout(element, 0.25);
    NSString* dom = StringAttribute(element, CFSTR("AXDOMIdentifier"));
    BOOL english = [EnglishField attributesWantEnglish:dom != nil ? @{@"AXDOMIdentifier": dom} : @{}];
    dispatch_async(dispatch_get_main_queue(), ^{
        if (generation == sGeneration)
            Apply(english);
    });
}

static void FocusChanged(AXObserverRef observer, AXUIElementRef element, CFStringRef notification, void* context) {
    if (element == NULL)
        return;
    uint64_t generation = sGeneration;
    CFRetain(element);
    dispatch_async(Queue(), ^{
        Judge(element, generation);
        CFRelease(element);
    });
}

//Main thread: forgets the watched application at once. The goodbye to it is an Accessibility message, so it is said on Queue(),
//where the observer and the application element are also let go (after anything Queue() was still doing with them).
static void Detach(void) {
    AXObserverRef observer = sObserver;
    AXUIElementRef application = sApplication;
    sObserver = NULL;
    sApplication = NULL;
    if (observer == NULL)
        return;
    CFRunLoopRemoveSource(CFRunLoopGetMain(), AXObserverGetRunLoopSource(observer), kCFRunLoopDefaultMode);
    dispatch_async(Queue(), ^{
        AXObserverRemoveNotification(observer, application, kAXFocusedUIElementChangedNotification);
        CFRelease(observer);
        CFRelease(application);
    });
}

//On Queue(): every message to the application is sent from here, never from the main thread, where the event tap runs (a main
//thread stuck on a slow application has cost the tap before). The main thread only puts the observer on its run loop, unless
//another application came to the front meanwhile. Then one look at the field that has the keyboard already: coming back to the
//window while the address field still has it, no focus change is told.
static void Attach(pid_t pid, uint64_t generation) {
    AXUIElementRef application = AXUIElementCreateApplication(pid);
    if (application == NULL)
        return;
    AXUIElementSetMessagingTimeout(application, 0.25);
    //Chromium and Electron describe their fields, and say when the focus moves between them, only once asked to
    AXUIElementSetAttributeValue(application, CFSTR("AXManualAccessibility"), kCFBooleanTrue);
    AXObserverRef observer = NULL;
    if (AXObserverCreate(pid, FocusChanged, &observer) != kAXErrorSuccess || observer == NULL) {
        CFRelease(application);
        return;
    }
    if (AXObserverAddNotification(observer, application, kAXFocusedUIElementChangedNotification, NULL) != kAXErrorSuccess) {
        CFRelease(observer);
        CFRelease(application);
        return;
    }
    dispatch_async(dispatch_get_main_queue(), ^{
        if (generation != sGeneration) {
            //too late: another application is in front
            dispatch_async(Queue(), ^{
                AXObserverRemoveNotification(observer, application, kAXFocusedUIElementChangedNotification);
                CFRelease(observer);
                CFRelease(application);
            });
            return;
        }
        Detach();
        CFRunLoopAddSource(CFRunLoopGetMain(), AXObserverGetRunLoopSource(observer), kCFRunLoopDefaultMode);
        sObserver = observer;
        sApplication = application;
    });
    //still ours: whoever lets the element go does it on Queue(), after this
    CFTypeRef focused = NULL;
    if (AXUIElementCopyAttributeValue(application, kAXFocusedUIElementAttribute, &focused) == kAXErrorSuccess && focused != NULL &&
        CFGetTypeID(focused) == AXUIElementGetTypeID())
        Judge((AXUIElementRef)focused, generation);
    if (focused != NULL)
        CFRelease(focused);
}

@implementation EnglishField

+(BOOL)attributesWantEnglish:(NSDictionary<NSString*, NSString*>*)attributes {
    NSString* dom = attributes[@"AXDOMIdentifier"];
    return dom.length > 0 && [EnglishFieldIds() containsObject:dom];
}

+(BOOL)watchesApplication:(NSString*)bundleId {
    return bundleId.length > 0 && [WatchedApplications() containsObject:bundleId];
}

+(void)focusIsInEnglishField:(BOOL)english {
    Apply(english);
}

+(void)frontApplicationWillChange {
    sGeneration++;
    Detach();
    Apply(NO);
}

+(void)frontApplicationDidChange {
    NSRunningApplication* front = [[NSWorkspace sharedWorkspace] frontmostApplication];
    if (front == nil || ![self watchesApplication:front.bundleIdentifier])
        return;
    pid_t pid = front.processIdentifier;
    uint64_t generation = sGeneration;
    dispatch_async(Queue(), ^{
        Attach(pid, generation);
    });
}

+(void)stop {
    sGeneration++;
    Detach();
    Apply(NO);
}

@end

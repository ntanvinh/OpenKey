//
//  Does VAir Browser's address field type in English, and does Vietnamese come back after it? The rule and the switching,
//  standalone: the engine is replaced by the two things EnglishField uses (the language and the quiet switch).
//
//  VOK_PROBE_PID=<pid of a running VAir Browser> additionally asks whether its focused field is the address field (read-only).
//

#import <Cocoa/Cocoa.h>
#import <ApplicationServices/ApplicationServices.h>
#import "EnglishField.h"

int vLanguage = 1;
static int quietSwitches;
void SetLanguageQuietly(int language) {
    vLanguage = language;
    quietSwitches++;
}

static int failures;
#define CHECK(c, m) do { if (!(c)) { printf("FAIL: %s\n", m); failures++; } } while (0)

static void Reset(int language) {
    [EnglishField stop];
    vLanguage = language;
    quietSwitches = 0;
}

int main(void) {
    @autoreleasepool {
        //the rule: VAir's address field, by the DOM id Chromium reports; nothing else
        //what Accessibility answered for the field in VAir on 2026-11-29 (a Swift probe of a running VAir)
        NSDictionary* address = @{@"AXDOMIdentifier": @"vair-address", @"AXRole": @"AXTextField", @"AXSubrole": @"AXSearchField"};
        NSDictionary* searchBox = @{@"AXRole": @"AXTextField", @"AXSubrole": @"AXSearchField", @"AXDOMIdentifier": @"q"};
        CHECK([EnglishField attributesWantEnglish:address], "VAir's address field is an English field");
        CHECK(![EnglishField attributesWantEnglish:searchBox], "a web page's search box is not (same subrole)");
        CHECK(![EnglishField attributesWantEnglish:@{@"AXDOMIdentifier": @"VAIR-ADDRESS"}], "the id matches exactly");
        CHECK(![EnglishField attributesWantEnglish:@{}], "a field that tells nothing is not");
        CHECK([EnglishField watchesApplication:@"vn.io.lssoft.vairbrowser"], "VAir Browser is watched");
        CHECK([EnglishField watchesApplication:@"com.github.Electron"], "its development build (plain Electron) is watched");
        CHECK(![EnglishField watchesApplication:@"com.google.Chrome"] && ![EnglishField watchesApplication:@"com.apple.Safari"] &&
              ![EnglishField watchesApplication:nil], "other browsers are not, for now");

        //Vietnamese on: the field takes it away, leaving the field gives it back
        Reset(1);
        [EnglishField focusIsInEnglishField:YES];
        CHECK(vLanguage == 0 && quietSwitches == 1, "focusing the address field switches to English");
        [EnglishField focusIsInEnglishField:YES];
        CHECK(vLanguage == 0 && quietSwitches == 1, "staying in it changes nothing");
        [EnglishField focusIsInEnglishField:NO];
        CHECK(vLanguage == 1 && quietSwitches == 2, "leaving it gives Vietnamese back");
        [EnglishField focusIsInEnglishField:NO];
        CHECK(quietSwitches == 2, "another ordinary field changes nothing");

        //English already: nothing is taken, nothing given back
        Reset(0);
        [EnglishField focusIsInEnglishField:YES];
        [EnglishField focusIsInEnglishField:NO];
        CHECK(vLanguage == 0 && quietSwitches == 0, "a person typing English keeps English, in the field and after");

        //the person switches back to Vietnamese inside the field (a Vietnamese search): their choice stays
        Reset(1);
        [EnglishField focusIsInEnglishField:YES];
        vLanguage = 1; //their shortcut
        [EnglishField focusIsInEnglishField:NO];
        CHECK(vLanguage == 1 && quietSwitches == 1, "a switch made in the field is not undone on leaving");

        //another application comes to the front while the field has the keyboard: Vietnamese first, before Smart Switch Key looks
        Reset(1);
        [EnglishField focusIsInEnglishField:YES];
        [EnglishField frontApplicationWillChange];
        CHECK(vLanguage == 1 && quietSwitches == 2, "leaving the app gives Vietnamese back before Smart Switch Key runs");

        //quitting while in the field: the saved language stays the person's
        Reset(1);
        [EnglishField focusIsInEnglishField:YES];
        [EnglishField stop];
        CHECK(vLanguage == 1, "quitting gives Vietnamese back");

        //optional: a real running VAir Browser, read-only
        const char* pidText = getenv("VOK_PROBE_PID");
        if (pidText != NULL) {
            AXUIElementRef app = AXUIElementCreateApplication((pid_t)atoi(pidText));
            AXUIElementSetAttributeValue(app, CFSTR("AXManualAccessibility"), kCFBooleanTrue);
            CFTypeRef focused = NULL, dom = NULL;
            if (AXUIElementCopyAttributeValue(app, kAXFocusedUIElementAttribute, &focused) == kAXErrorSuccess && focused != NULL)
                AXUIElementCopyAttributeValue((AXUIElementRef)focused, CFSTR("AXDOMIdentifier"), &dom);
            NSString* id = dom != NULL && CFGetTypeID(dom) == CFStringGetTypeID() ? (__bridge NSString*)dom : @"";
            printf("probe: focused field AXDOMIdentifier=\"%s\" english=%s\n", id.UTF8String,
                   [EnglishField attributesWantEnglish:@{@"AXDOMIdentifier": id}] ? "yes" : "no");
            if (dom) CFRelease(dom);
            if (focused) CFRelease(focused);
            CFRelease(app);
        }
    }
    if (failures == 0)
        printf("english_field_test: all passed\n");
    return failures == 0 ? 0 : 1;
}

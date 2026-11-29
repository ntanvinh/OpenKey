//
//  EnglishField.h
//  VOpenKey
//
//  Fields where only English is typed: the address field of VAir Browser (a web address or a search, typed with Telex it
//  would turn "vnexpress.net" into "vnẽpress.net"). While such a field has the keyboard, typing Vietnamese is switched off;
//  it comes back when the field loses the keyboard. The switch is not remembered for the application (Smart Switch Key keeps
//  what the person chose for it), and a switch the person makes while in the field is theirs: it is left as it is.
//
//  The field is recognised through macOS Accessibility: VAir gives it the DOM id "vair-address", which Chromium reports as
//  AXDOMIdentifier (its subrole, AXSearchField, is the same as every search box of every web page, so it cannot be used).
//  Only VAir's own processes are watched: the installed app and the plain Electron app of its development build.
//

#import <Cocoa/Cocoa.h>

@interface EnglishField : NSObject

/// The answers of a focused element's Accessibility attributes, keyed by attribute name ("AXDOMIdentifier", ...).
/// YES for a field where only English is typed.
+(BOOL)attributesWantEnglish:(NSDictionary<NSString*, NSString*>*)attributes;

/// YES for an application whose focused field is watched (VAir Browser).
+(BOOL)watchesApplication:(NSString*)bundleId;

/// Main thread. What the focus watcher does once it knows what the focused field is: YES takes Vietnamese away (if it is on),
/// NO gives it back (if a field had taken it and the person did not switch it back themselves).
+(void)focusIsInEnglishField:(BOOL)english;

/// Before Smart Switch Key looks at the application that came to the front: Vietnamese comes back if a field had taken it,
/// so the other application is never remembered as an English one because of VAir's address field.
+(void)frontApplicationWillChange;

/// After: watches the new front application's focused field, and looks at the field that has the keyboard already.
+(void)frontApplicationDidChange;

/// Stops watching and gives Vietnamese back if a field had taken it (on quit: the saved language stays the person's).
+(void)stop;

@end

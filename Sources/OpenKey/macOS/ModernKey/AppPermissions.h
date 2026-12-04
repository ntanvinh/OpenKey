//
//  AppPermissions.h
//  VOpenKey
//
//  The privacy permission VOpenKey needs to see the keys being typed and replace them: Accessibility, and only that.
//  The keyboard hook is an event tap that changes events (not listen-only), and macOS lets such a tap see the keys when the app is
//  trusted for Accessibility; Input Monitoring is the permission of listen-only taps. The original OpenKey asked for Accessibility
//  only, on every macOS from 10.10 on. Requiring Input Monitoring as well (2.1.0 to 3.7.35) left people on macOS 12 stuck on the
//  first window: the switch of that permission did not turn on in the running app, so the keyboard never started.
//

#import <Cocoa/Cocoa.h>

@interface AppPermissions : NSObject

// Accessibility: lets the app post the corrected characters.
+(BOOL)accessibilityGranted;
+(BOOL)allGranted;

// Adds the app to the list in System Settings (macOS shows its own prompt) and opens the pane, where
// all that is left for the user is to turn the switch on.
+(void)requestAccessibility;

+(void)openAccessibilitySettings;

@end

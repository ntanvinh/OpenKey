//
//  SecureInputMonitor.h
//  ModernKey
//
//  While any app holds macOS "secure event input" (password fields, Terminal's "Secure Keyboard Entry", or an app
//  that forgot to release it) macOS hides every key event from event taps, so OpenKey cannot convert anything.
//  This is by design and cannot be worked around from an event tap. What this class does instead (owner, 2026-12-10: Vietnamese must
//  still be typed while secure input is on, whoever holds it):
//  - while VOpenKey AI is in Vietnamese, macOS' own Vietnamese input source (Telex/VNI, picked from the input type) types in its place
//    in the application in front, and OpenKey takes over again when secure input is released.
//  - except where a secret is typed, because macOS' input source would convert it too: a password field in the application in front
//    (asked through Accessibility, and asked again every second while macOS' source types), the password prompts of macOS, the lock
//    screen, a terminal with Secure Keyboard Entry on, a helper or menu bar application. The status icon then shows English.
//  The saved language setting is left alone on purpose: changing it would also teach Smart Switch Key that the app holding secure
//  input is an English app.
//
//  CAUTION, measured 2026-11-09 on macOS 15: the process number macOS gives (kCGSSessionSecureInputPID) is the one of the
//  application in FRONT, not of the one that holds secure input. With a process in the background holding it (a command line
//  tool and an accessory application were tried) macOS named the front application, named the next one as soon as the person
//  switched, and never named the real holder. So the name is a fact only where something confirms it (see SecureInputHolder
//  doubt). Until 2026-12-10 macOS' input source took over only for "an ordinary app in the background", which for that reason never
//  happened: the rule now looks at where the person types instead.
//

#ifndef SecureInputMonitor_h
#define SecureInputMonitor_h

#import <Cocoa/Cocoa.h>
#import "SecureInputHolder.h"
#import "SensitiveField.h"

// How long macOS' own Vietnamese input source has to be wanted without a "no" in between before it takes over (seconds): a password field
// that gets the keyboard at the moment secure input goes on is found out before anything is typed in it.
extern const NSTimeInterval SecureInputFallbackDelay;

// Asks whether the field that has the keyboard in an application holds a secret (SensitiveField is what VOpenKey AI passes). Called off
// the main thread, once each time macOS names another application: a password field in the application macOS names confirms that it
// is the one holding secure input.
typedef SensitiveFieldVerdict (^SecureInputFieldVerdictProvider)(pid_t pid);

// Posted when +isOpenKeyBlind, +isFallbackActive, +statusDescription or +currentHolder changes.
extern NSString* const SecureInputMonitorDidChangeNotification;

@interface SecureInputMonitor : NSObject

+(void)start;
+(void)stop;

// Gives the monitor the way to look into the field that has the keyboard. nil (the default): no name is confirmed that way.
+(void)setFieldVerdictProvider:(SecureInputFieldVerdictProvider)provider;

// For tests: the clock the monitor measures time with (seconds, steady). nil puts the system clock back.
+(void)setClockForTesting:(NSTimeInterval (^)(void))clock;
// For tests: the process number of the application in front. nil puts NSWorkspace back.
+(void)setFrontmostApplicationForTesting:(pid_t (^)(void))frontmost;

// YES while secure input is on and nothing types Vietnamese in OpenKey's place: the icon should show English.
+(BOOL)isOpenKeyBlind;

// YES while macOS' own Vietnamese input source is standing in for OpenKey. OpenKey must leave keys alone then.
+(BOOL)isFallbackActive;

// YES while secure input is on (whether or not macOS' input source stands in): OpenKey sees no key, so a Vietnamese input source of
// macOS that the person picks by hand cannot convert anything twice and must be left alone.
+(BOOL)isSecureInputOn;

// To be called when a key event reached the event tap while the fallback is active: keys only reach an event tap
// once secure input is released, so OpenKey should take over again without waiting for the next poll.
+(void)secureInputMayHaveEnded;

// Name of the app holding secure input, nil when it is off or unknown.
+(NSString*)holderName;

// Everything that can be found out about the process holding secure input (name, bundle id, process number, path, since
// when it runs...): nil while secure input is off. Its role says whether it is the app being typed in. SecureInputWindow
// shows it so that a person can track the program down.
+(SecureInputHolder*)currentHolder;

// The holder of the most recent time secure input was on: still there after it was released, so that the window can say
// who it was. nil if secure input has not been on since VOpenKey AI started.
+(SecureInputHolder*)lastHolder;
// When secure input was last released, nil if it has not been since VOpenKey AI started.
+(NSDate*)lastReleaseDate;

// For a tooltip: who is holding secure input and what is going on. nil while secure input is off.
+(NSString*)statusDescription;

@end

#endif /* SecureInputMonitor_h */

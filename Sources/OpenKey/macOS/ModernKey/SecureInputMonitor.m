//
//  SecureInputMonitor.m
//  ModernKey
//
//  See SecureInputMonitor.h
//

#import "SecureInputMonitor.h"
#import <Carbon/Carbon.h>
#import "Diagnostics.h"
#import "SuggestionController.h"

extern int vLanguage;
extern int vInputType;
extern void RequestNewSession(void);

NSString* const SecureInputMonitorDidChangeNotification = @"SecureInputMonitorDidChangeNotification";

//hidden switch, off with: defaults write vn.io.lssoft.vopenkey vSecureInputFallback -int 0
static NSString* const kFallbackKey = @"vSecureInputFallback";

//macOS' own Vietnamese input sources
static NSString* const kMacTelex = @"com.apple.inputmethod.VietnameseIM.VietnameseTelex";
static NSString* const kMacSimpleTelex = @"com.apple.inputmethod.VietnameseIM.VietnameseSimpleTelex";
static NSString* const kMacVNI = @"com.apple.inputmethod.VietnameseIM.VietnameseVNI";

//not public API, but the keys every tool that reports "secure input is on" relies on
static NSString* const kSecureInputPIDKey = @"kCGSSessionSecureInputPID";
static NSString* const kScreenIsLockedKey = @"CGSSessionScreenIsLocked";

static NSTimer* _timer;
static id _activationObserver;
static BOOL _secure;
static BOOL _active;                        //macOS' input source is standing in for OpenKey
static TISInputSourceRef _savedSource;      //what to give back once secure input is released
static TISInputSourceRef _fallbackSource;   //what we switched to
static BOOL _noSourceAvailable;
static NSString* _description;
static NSString* _holderName;
static SecureInputHolder* _holder;
static SecureInputHolder* _lastHolder;
static NSDate* _lastReleaseDate;
static pid_t _lastOtherFrontPID;            //the app the person was typing in, not counting VOpenKey AI's own windows
static BOOL _publishedSecure, _publishedActive;
static SecureInputHolder* _publishedHolder;
static NSMutableArray<SecureInputHolder*>* _period;   //every process macOS named during the current (or the last) time secure input was on, oldest first

static NSTimeInterval (^sClock)(void);                //a test's clock
static pid_t (^sFrontmost)(void);                     //a test's application in front
static NSTimeInterval _fallbackWantedSince = -1;      //since when macOS' input source has been wanted without a break, -1 when it is not wanted
static SecureInputFieldVerdictProvider sFieldVerdictProvider;
static NSMutableDictionary<NSNumber*, NSNumber*>* _fieldVerdicts;   //what was found in the field of an application macOS named, this time secure input is on
static pid_t _fieldQueryPID;                          //the application whose field was asked about last
static NSTimeInterval _fieldAskedAt = -1;             //when (Now()) it was asked about
static BOOL _fieldQueryInFlight;                      //an answer is on its way
static NSUInteger _fieldQueryCount;                   //counts the questions: only the answer to the latest one says that none is on its way
static NSUInteger _stretch;                           //counts the times secure input went on: an answer that comes late is for an earlier one
static dispatch_queue_t _fieldQueue;                  //where the field of another application is looked into, never on the main thread
static dispatch_queue_t _suspectQueue;                //where process arguments are scanned for headless browsers, never on the main thread
static NSArray<SecureInputSuspect*>* _backgroundSuspects;
static NSTimeInterval _lastBackgroundScan = -1;
static BOOL _backgroundScanInFlight;
static NSMutableArray<NSNumber*>* _recentOnTimes;     //timestamps (Now()) of recent OFF -> ON transitions, to spot intermittent flapping

static const NSTimeInterval kFlappingWindow = 60.0;
static const NSTimeInterval kBackgroundScanInterval = 3.0;
//While macOS' input source may type for OpenKey, the field the person types in is looked at again this often: moving into a password field
//of the same application must take it away (in a stretch secure input was already on, nothing else says so)
static const NSTimeInterval kFieldRecheckInterval = 1.0;

static NSTimeInterval Now(void) {
    return sClock != nil ? sClock() : [NSProcessInfo processInfo].systemUptime;
}

//macOS names one process only, and it is not always the right one: it has named VOpenKey AI itself while a remote desktop manager held
//secure input. This process holds secure input only while a password field of its own is being edited (AppKit turns it on when a
//NSSecureTextField starts editing and off when it stops, and VOpenKey AI has no other way to take it): so when macOS names it and no such
//field is being edited, the name is wrong.
static BOOL OwnProcessEditsSecureField(void) {
    for (NSWindow* window in [NSApp windows]) {
        NSResponder* responder = window.firstResponder;
        if ([responder isKindOfClass:[NSTextView class]] && ((NSTextView*)responder).fieldEditor &&
            [((NSTextView*)responder).delegate isKindOfClass:[NSSecureTextField class]])
            return YES;
    }
    return NO;
}

//What to do about macOS' own Vietnamese input source this time the situation is looked at
typedef NS_ENUM(NSInteger, FallbackDecision) {
    FallbackNo,             //it must not type: a secret is typed where the person types, or it is not the person's session
    FallbackUndecided,      //not known yet (the field is being looked at, a switch of the front application): leave things as they are
    FallbackYes             //it should type Vietnamese in OpenKey's place
};

static NSString* SourceID(TISInputSourceRef source) {
    return source != NULL ? (__bridge NSString*)TISGetInputSourceProperty(source, kTISPropertyInputSourceID) : nil;
}

static BOOL IsKeyboardLayout(TISInputSourceRef source) {
    CFStringRef type = (CFStringRef)TISGetInputSourceProperty(source, kTISPropertyInputSourceType);
    return type != NULL && CFEqual(type, kTISTypeKeyboardLayout);
}

//macOS' Vietnamese input source closest to the way OpenKey is typing, NULL if the user has not enabled one
static TISInputSourceRef CopyMacVietnameseSource(void) {
    NSArray* candidates;
    switch (vInputType) {
        case 1:  candidates = @[kMacVNI]; break;
        case 2:
        case 3:  candidates = @[kMacSimpleTelex, kMacTelex]; break;
        default: candidates = @[kMacTelex, kMacSimpleTelex]; break;
    }
    for (NSString* sourceID in candidates) {
        NSDictionary* filter = @{(__bridge NSString*)kTISPropertyInputSourceID: sourceID};
        CFArrayRef list = TISCreateInputSourceList((__bridge CFDictionaryRef)filter, false); //enabled sources only
        if (list == NULL)
            continue;
        TISInputSourceRef found = NULL;
        if (CFArrayGetCount(list) > 0) {
            TISInputSourceRef source = (TISInputSourceRef)CFArrayGetValueAtIndex(list, 0);
            CFBooleanRef selectable = (CFBooleanRef)TISGetInputSourceProperty(source, kTISPropertyInputSourceIsSelectCapable);
            if (selectable != NULL && CFBooleanGetValue(selectable))
                found = (TISInputSourceRef)CFRetain(source);
        }
        CFRelease(list);
        if (found != NULL)
            return found;
    }
    return NULL;
}

@implementation SecureInputMonitor

+(void)initialize {
    if (self == [SecureInputMonitor class])
        [[NSUserDefaults standardUserDefaults] registerDefaults:@{kFallbackKey: @YES}];
}

const NSTimeInterval SecureInputFallbackDelay = 1.0;

+(void)setFieldVerdictProvider:(SecureInputFieldVerdictProvider)provider {
    sFieldVerdictProvider = [provider copy];
}

+(void)setClockForTesting:(NSTimeInterval (^)(void))clock {
    sClock = [clock copy];
}

+(void)setFrontmostApplicationForTesting:(pid_t (^)(void))frontmost {
    sFrontmost = [frontmost copy];
}

+(BOOL)isOpenKeyBlind {
    return _secure && !_active;
}

+(BOOL)isFallbackActive {
    return _active;
}

+(BOOL)isSecureInputOn {
    return _secure;
}

//not in the header: lets a test wait until the answer about a field has come back to the main thread
+(BOOL)fieldQueryInFlight {
    return _fieldQueryInFlight;
}

+(NSString*)statusDescription {
    return _description;
}

+(NSString*)holderName {
    return _holderName;
}

+(SecureInputHolder*)currentHolder {
    return _holder;
}

+(SecureInputHolder*)lastHolder {
    return _lastHolder;
}

+(NSDate*)lastReleaseDate {
    return _lastReleaseDate;
}

//Everything here runs on the main thread, the same one the event tap callback runs on.
+(void)start {
    if (_timer != nil)
        return;

    //secure input can only be polled, macOS does not tell when it changes
    _timer = [NSTimer timerWithTimeInterval:0.5 target:self selector:@selector(evaluate) userInfo:nil repeats:YES];
    _timer.tolerance = 0.1;
    [[NSRunLoop mainRunLoop] addTimer:_timer forMode:NSRunLoopCommonModes];

    //what matters is whether the app being typed in is the one holding secure input, so look again on every focus change
    _activationObserver = [[[NSWorkspace sharedWorkspace] notificationCenter]
                           addObserverForName:NSWorkspaceDidActivateApplicationNotification
                           object:nil
                           queue:[NSOperationQueue mainQueue]
                           usingBlock:^(NSNotification* note) {
        [self evaluate];
    }];

    [self evaluate];
}

+(void)stop {
    if (_timer == nil)
        return;
    [_timer invalidate];
    _timer = nil;
    [[[NSWorkspace sharedWorkspace] notificationCenter] removeObserver:_activationObserver];
    _activationObserver = nil;

    if (_active)
        [self disengage];
    _secure = NO;
    _noSourceAvailable = NO;
    _holder = nil;
    _fallbackWantedSince = -1;
    _fieldVerdicts = nil;
    _fieldQueryPID = 0;
    _fieldAskedAt = -1;
    _fieldQueryInFlight = NO;
    _backgroundSuspects = nil;
    _lastBackgroundScan = -1;
    _backgroundScanInFlight = NO;
    _recentOnTimes = nil;
    _stretch++;                                 //an answer still on its way is for a time that is over
    [self publishDescription:nil];
}

+(void)secureInputMayHaveEnded {
    //not worth slowing down the event tap callback for
    dispatch_async(dispatch_get_main_queue(), ^{
        [self evaluate];
    });
}

+(void)pruneRecentOnTimes:(NSTimeInterval)now {
    if (_recentOnTimes.count == 0)
        return;
    NSIndexSet* stale = [_recentOnTimes indexesOfObjectsPassingTest:^BOOL(NSNumber* ts, NSUInteger idx, BOOL* stop) {
        return now - ts.doubleValue > kFlappingWindow;
    }];
    if (stale.count > 0)
        [_recentOnTimes removeObjectsAtIndexes:stale];
}

+(void)evaluate {
    if (_timer == nil)
        return;

    //VOpenKey AI's own windows (the one that lists the holder of secure input) take the focus away from the app the person
    //was typing in, but that app is the one the holder is compared with
    pid_t frontmostPID = sFrontmost != nil ? sFrontmost() : [NSWorkspace sharedWorkspace].frontmostApplication.processIdentifier;
    if (frontmostPID != getpid())
        _lastOtherFrontPID = frontmostPID;

    NSTimeInterval now = Now();
    BOOL secure = IsSecureEventInputEnabled();
    if (secure != _secure) {
        _secure = secure;
        _noSourceAvailable = NO;
        if (!secure)
            _lastReleaseDate = [NSDate date];
        else {
            _period = [NSMutableArray array];       //a new time secure input is on: nobody has been named yet,
            _fieldVerdicts = [NSMutableDictionary dictionary];   //and nothing is known about the fields
            _fieldQueryPID = 0;
            _fieldAskedAt = -1;
            _fieldQueryInFlight = NO;
            _lastBackgroundScan = -1;               //scan running headless/automated browsers for this new stretch
            if (_recentOnTimes == nil)
                _recentOnTimes = [NSMutableArray array];
            [_recentOnTimes addObject:@(now)];
            [self pruneRecentOnTimes:now];
            _stretch++;
        }
        //keys typed while macOS hides them were never seen, what OpenKey remembers of the current word is stale
        RequestNewSession();
        //and the suggestion bar of the field before would stay up over a password field, which no key can take away any more
        [SuggestionController reset];
    }

    NSString* holderName = nil;
    SecureInputHolder* snapshot = nil;
    FallbackDecision decision = FallbackNo;
    if (secure) {
        [self pruneRecentOnTimes:now];
        NSDictionary* session = CFBridgingRelease(CGSessionCopyCurrentDictionary());
        pid_t holderPID = [session[kSecureInputPIDKey] intValue];
        NSRunningApplication* holder = holderPID > 0 ? [NSRunningApplication runningApplicationWithProcessIdentifier:holderPID] : nil;

        NSNumber* onConsole = session[(__bridge NSString*)kCGSessionOnConsoleKey];
        BOOL sessionInFront = (onConsole == nil || onConsole.boolValue) && ![session[kScreenIsLockedKey] boolValue];
        SecureInputHolder* named = [SecureInputHolder holderForPID:holderPID sessionInFront:sessionInFront frontmostPID:_lastOtherFrontPID];
        snapshot = [self checked:named now:now];
        //not only apps have a name: a process that is not one is named by the program it runs
        holderName = holder.localizedName ?: snapshot.name;

        //nothing to hand over while OpenKey is in English mode
        if (vLanguage == 1 && [[NSUserDefaults standardUserDefaults] boolForKey:kFallbackKey])
            decision = [self fallbackDecisionFor:named];
    }

    //Whoever holds secure input, OpenKey sees no key until it is released (owner, 2026-12-10: Vietnamese must still be typed then), so
    //macOS' own Vietnamese input source types in its place, except where a secret is typed. It takes over once it has been wanted for
    //SecureInputFallbackDelay without a "no" in between, and gives the input source back at once on a "no"
    if (decision == FallbackNo)
        _fallbackWantedSince = -1;
    else if (decision == FallbackYes && _fallbackWantedSince < 0)
        _fallbackWantedSince = now;
    if (decision == FallbackYes && !_active && now - _fallbackWantedSince >= SecureInputFallbackDelay)
        [self engage];
    else if (decision == FallbackNo && _active)
        [self disengage];

    static BOOL loggedSecure = NO;
    if (secure != loggedSecure) {
        loggedSecure = secure;
        VOKDiag(@"secure", @"secure input %@ (holder: %@, VOpenKey AI in Vietnamese: %d, macOS' Vietnamese source stands in: %d)",
                secure ? @"ON" : @"released", holderName ?: @"none/unknown", vLanguage == 1, _active);
    }
    _holderName = secure ? holderName : nil;
    _holder = snapshot;
    if (snapshot != nil)
        _lastHolder = snapshot;
    NSString* description = nil;
    if (secure) {
        NSString* by = holderName != nil ? holderName : @"một ứng dụng khác";
        if (snapshot.doubt.length > 0)
            by = [by stringByAppendingString:@" (theo macOS, có thể không đúng)"];
        if (_active) {
            description = [NSString stringWithFormat:@"Secure Input đang bật bởi %@: đang dùng bộ gõ Vietnamese của macOS thay cho OpenKey.", by];
        } else if (vLanguage != 1) {
            description = [NSString stringWithFormat:@"Secure Input đang bật bởi %@.", by];
        } else {
            description = [NSString stringWithFormat:@"Secure Input đang bật bởi %@: macOS không cho OpenKey đọc phím nên tạm chuyển sang tiếng Anh "
                           "(ở ô mật khẩu, hộp mật khẩu của macOS hay màn hình khoá, bộ gõ Vietnamese của macOS không được dùng thay).", by];
            if (_noSourceAvailable)
                description = [description stringByAppendingString:@"\nHãy bật bộ gõ Vietnamese của macOS (Cài đặt hệ thống > Bàn phím > Nguồn đầu vào) để OpenKey tự chuyển sang khi cần."];
        }
        if (snapshot.suspects.count > 0)
            description = [description stringByAppendingFormat:@"\nCũng đang chạy và hay giữ Secure Input: %@.",
                           [[snapshot.suspects valueForKey:@"name"] componentsJoinedByString:@", "]];
    }
    [self publishDescription:description];
}

//May macOS' own Vietnamese input source type where the person types? macOS names the application in front (see the header), which is
//where the keys go, so what matters is whether a secret is typed there: macOS' input source would convert it too (a password "aa" would
//become "â"). The holder may well be another application: that does not matter, OpenKey sees no key either way.
+(FallbackDecision)fallbackDecisionFor:(SecureInputHolder*)named {
    if (named.pid > 0 && named.pid == getpid())
        return OwnProcessEditsSecureField() ? FallbackNo : FallbackYes;
    switch (named.role) {
        case SecureInputHolderRoleFrontApp:
            break;
        case SecureInputHolderRoleBackgroundApp:
            //for a moment after a switch of the front application macOS still names the one before
            return FallbackUndecided;
        default:
            //the lock screen, another user's session, the password prompts of macOS (loginwindow, SecurityAgent, NetAuthAgent...),
            //a helper or a menu bar application (often a password prompt of its own), nobody named: a password may be typed there
            return FallbackNo;
    }
    //a terminal with Secure Keyboard Entry on: commands and passwords look the same to us
    if ([SecureInputSuspect secureKeyboardEntryIsOnForPID:named.pid])
        return FallbackNo;
    if (sFieldVerdictProvider == nil)
        return FallbackYes;
    NSNumber* verdict = _fieldVerdicts[@(named.pid)];
    if (verdict == nil)
        return FallbackUndecided;                           //being looked at
    return verdict.integerValue == SensitiveFieldSensitive ? FallbackNo : FallbackYes;
}

//Looks into the field that has the keyboard in the application macOS names, off the main thread: a password field there confirms that
//the application holds secure input (what macOS names is the application in front, which says nothing about who holds it), and keeps
//macOS' Vietnamese input source away from it. Asked each time macOS names another application, and again every kFieldRecheckInterval
//while macOS' input source may type for OpenKey; the answer comes back to the main thread and the situation is looked at again.
+(void)askFieldOf:(pid_t)pid {
    SecureInputFieldVerdictProvider provider = sFieldVerdictProvider;
    if (provider == nil || pid <= 0)
        return;
    NSTimeInterval now = Now();
    BOOL another = pid != _fieldQueryPID;
    if (!another) {
        BOOL mayType = vLanguage == 1 && [[NSUserDefaults standardUserDefaults] boolForKey:kFallbackKey];
        if (!mayType || _fieldQueryInFlight || _fieldVerdicts[@(pid)] == nil || now - _fieldAskedAt < kFieldRecheckInterval)
            return;
    } else {
        _fieldQueryPID = pid;
        [_fieldVerdicts removeObjectForKey:@(pid)];     //what was found there last time no longer counts
    }
    _fieldAskedAt = now;
    _fieldQueryInFlight = YES;
    NSUInteger question = ++_fieldQueryCount;
    NSUInteger stretch = _stretch;
    if (_fieldQueue == nil)
        _fieldQueue = dispatch_queue_create("vn.io.lssoft.vopenkey.secureinput.field", DISPATCH_QUEUE_SERIAL);
    dispatch_async(_fieldQueue, ^{
        SensitiveFieldVerdict verdict = provider(pid);
        dispatch_async(dispatch_get_main_queue(), ^{
            if (question == _fieldQueryCount) {
                _fieldQueryInFlight = NO;
                _fieldAskedAt = Now();                  //the next look is a second after this answer, not after the question
            }
            //the answer is for the application that was named then: not for another one, nor for an earlier time secure input was on
            if (stretch != _stretch || pid != _fieldQueryPID || !_secure)
                return;
            NSNumber* before = _fieldVerdicts[@(pid)];
            _fieldVerdicts[@(pid)] = @(verdict);
            if (before == nil || before.integerValue != verdict)
                [self evaluate];
        });
    });
}

//Scans running processes off the main thread for headless/automated browsers (e.g. Chrome --headless, Playwright, Puppeteer),
//which trigger macOS Secure Event Input globally whenever a hidden page focuses <input type="password">.
+(void)scanBackgroundSuspectsIfNeeded:(NSTimeInterval)now {
    if (_backgroundScanInFlight)
        return;
    if (_lastBackgroundScan >= 0 && now - _lastBackgroundScan < kBackgroundScanInterval)
        return;
    _backgroundScanInFlight = YES;
    _lastBackgroundScan = now;
    if (_suspectQueue == nil)
        _suspectQueue = dispatch_queue_create("vn.io.lssoft.vopenkey.secureinput.suspects", DISPATCH_QUEUE_SERIAL);
    pid_t selfPID = getpid();
    dispatch_async(_suspectQueue, ^{
        NSArray<SecureInputSuspect*>* found = [SecureInputSuspect runningHeadlessBrowserSuspectsExcludingPIDs:@[@(selfPID)]];
        dispatch_async(dispatch_get_main_queue(), ^{
            _backgroundScanInFlight = NO;
            if (_timer == nil)
                return;
            NSArray<SecureInputSuspect*>* previous = _backgroundSuspects ?: @[];
            BOOL changed = ![[previous valueForKey:@"pid"] isEqualToArray:[found valueForKey:@"pid"]] ||
                           ![[previous valueForKey:@"reason"] isEqualToArray:[found valueForKey:@"reason"]];
            _backgroundSuspects = found;
            if (changed && found.count > 0) {
                NSMutableArray* labels = [NSMutableArray array];
                for (SecureInputSuspect* s in found)
                    [labels addObject:[NSString stringWithFormat:@"%@ (%@)", s.name, s.reason]];
                VOKDiag(@"secure", @"headless/automated browser suspects running: %@", [labels componentsJoinedByString:@", "]);
            }
            if (changed && _secure)
                [self evaluate];
        });
    });
}

//What macOS named, checked against what can be seen from here: whom it named before during this time secure input has been on,
//whether the process it names could be holding it at all, and which other running applications are known to take it.
+(SecureInputHolder*)checked:(SecureInputHolder*)named now:(NSTimeInterval)now {
    if (_period == nil)
        _period = [NSMutableArray array];
    BOOL first = NO;
    NSMutableArray<SecureInputHolder*>* earlier = [NSMutableArray array];
    if (named.pid > 0) {
        BOOL known = NO;
        for (SecureInputHolder* before in _period) {
            if (before.pid == named.pid)
                known = YES;
            else
                [earlier addObject:before];
        }
        if (!known) {
            [_period addObject:named];
            first = YES;
        }
    }

    //What macOS names is the application in FRONT, not the one that holds secure input: measured on macOS 15 with a process in the
    //background holding it, the name was the front application, followed it to the next one when the person switched, and the
    //process that really held it was never named. The name is a fact only where something confirms it.
    NSString* doubt = nil;
    if (named.pid == getpid()) {
        if (!OwnProcessEditsSecureField()) {
            //this process holds it only while a password field of its own is being edited: none is, so macOS named it as the one in front
            doubt = [NSString stringWithFormat:@"macOS báo chính %@ giữ Secure Input, nhưng %@ không có ô mật khẩu nào đang mở nên không phải nó. "
                     "macOS chỉ báo ứng dụng đang ở phía trước chứ không báo ứng dụng giữ Secure Input: ứng dụng giữ thật là ứng dụng khác, thường là một ứng dụng chạy nền.",
                     named.displayName, named.displayName];
        }
    } else if (named.pid > 0 && named.processExists && named.role != SecureInputHolderRoleSystem &&
               named.role != SecureInputHolderRoleLockedSession && ![SecureInputSuspect secureKeyboardEntryIsOnForPID:named.pid]) {
        //(a number that names no process any more is not the application in front: it is stale, the window says so on its own)
        //the lock screen and the password prompts of macOS hold it while they are in front, and so does a terminal whose Secure
        //Keyboard Entry is on: those are confirmed. For any other application the name only says where the person types, unless the
        //field that has the keyboard in it is a password field: that is asked once each time macOS names another application.
        [self askFieldOf:named.pid];
        NSNumber* found = _fieldVerdicts[@(named.pid)];
        BOOL passwordField = found != nil && found.integerValue == SensitiveFieldSensitive;
        if (!passwordField) {
            doubt = [NSString stringWithFormat:@"macOS chỉ báo ứng dụng đang ở phía trước chứ không báo ứng dụng giữ Secure Input: %@ chỉ chắc chắn là nơi bạn đang gõ. "
                     "Nếu con trỏ không ở ô mật khẩu của %@ thì ứng dụng giữ thật là ứng dụng khác, thường là một ứng dụng chạy nền.",
                     named.displayName, named.displayName];
        }
    }

    //the lock screen and the password prompts of macOS are not what an application that is running in the background takes
    NSMutableArray<SecureInputSuspect*>* suspects = [NSMutableArray array];
    if (named.role != SecureInputHolderRoleSystem && named.role != SecureInputHolderRoleLockedSession) {
        [self scanBackgroundSuspectsIfNeeded:now];
        [suspects addObjectsFromArray:[SecureInputSuspect runningSuspectsExcludingPIDs:@[@(named.pid), @(getpid())]]];
        NSMutableSet<NSNumber*>* seenPIDs = [NSMutableSet setWithObjects:@(named.pid), @(getpid()), nil];
        for (SecureInputSuspect* s in suspects)
            [seenPIDs addObject:@(s.pid)];
        for (SecureInputSuspect* s in _backgroundSuspects) {
            if (![seenPIDs containsObject:@(s.pid)]) {
                [seenPIDs addObject:@(s.pid)];
                [suspects addObject:s];
            }
        }
    }

    NSUInteger recentToggles = _recentOnTimes.count >= 3 ? _recentOnTimes.count : 0;
    SecureInputHolder* checked = [named holderWithDoubt:doubt earlierReports:earlier suspects:suspects recentToggleCount:recentToggles];
    if (first) {
        //the evidence for the next time the name is wrong: who macOS named, who was in front, whom it named before, what else could be it
        VOKDiag(@"secure", @"macOS names %@ (pid %d) as the holder; in front: %@; named before in this stretch: %@; also running and known to take it: %@%@%@",
                named.displayName, named.pid, [NSWorkspace sharedWorkspace].frontmostApplication.bundleIdentifier ?: @"?",
                earlier.count > 0 ? [[earlier valueForKey:@"displayName"] componentsJoinedByString:@", "] : @"nobody",
                suspects.count > 0 ? [[suspects valueForKey:@"name"] componentsJoinedByString:@", "] : @"none",
                doubt != nil ? @"; name unconfirmed (macOS names the application in front, not the holder)" : @"",
                recentToggles >= 3 ? [NSString stringWithFormat:@"; flapping (%lu times in 60s)", (unsigned long)recentToggles] : @"");
    }
    return checked;
}

+(void)engage {
    TISInputSourceRef current = TISCopyCurrentKeyboardInputSource();
    if (current == NULL)
        return;
    //OpenKey is the one converting keys only while a plain keyboard layout (ABC, US...) is selected; if an input
    //method such as macOS' own is selected already, there is nothing to hand over
    if (!IsKeyboardLayout(current)) {
        CFRelease(current);
        return;
    }

    TISInputSourceRef target = CopyMacVietnameseSource();
    if (target == NULL) {
        CFRelease(current);
        if (!_noSourceAvailable) {
            _noSourceAvailable = YES;
            NSLog(@"Secure input is on but no macOS Vietnamese input source is enabled, nothing to switch to");
        }
        return;
    }

    OSStatus status = TISSelectInputSource(target);
    if (status != noErr) {
        NSLog(@"Could not switch to %@ (error %d)", SourceID(target), (int)status);
        CFRelease(current);
        CFRelease(target);
        return;
    }

    _savedSource = current;
    _fallbackSource = target;
    _active = YES;
    NSLog(@"Secure input is on, using %@ until it is released", SourceID(target));
    RequestNewSession();
}

+(void)disengage {
    //if the user picked another input source in the meantime, leave their choice alone
    TISInputSourceRef current = TISCopyCurrentKeyboardInputSource();
    if (current != NULL) {
        if ([SourceID(current) isEqualToString:SourceID(_fallbackSource)])
            TISSelectInputSource(_savedSource);
        CFRelease(current);
    }
    NSLog(@"Back to %@", SourceID(_savedSource));

    CFRelease(_savedSource);
    CFRelease(_fallbackSource);
    _savedSource = NULL;
    _fallbackSource = NULL;
    _active = NO;
    RequestNewSession();
}

+(void)publishDescription:(NSString*)description {
    BOOL sameDescription = description == _description || [description isEqualToString:_description];
    BOOL sameHolder = _holder == _publishedHolder || [_holder isEqualToHolder:_publishedHolder];
    if (_secure == _publishedSecure && _active == _publishedActive && sameDescription && sameHolder)
        return;
    _publishedSecure = _secure;
    _publishedActive = _active;
    _publishedHolder = _holder;
    _description = description;
    [[NSNotificationCenter defaultCenter] postNotificationName:SecureInputMonitorDidChangeNotification object:self];
}

@end

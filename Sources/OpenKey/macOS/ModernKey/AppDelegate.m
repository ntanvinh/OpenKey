//
//  AppDelegate.m
//  ModernKey
//
//  Created by Tuyen on 1/18/19.
//  Copyright © 2019 Tuyen Mai. All rights reserved.
//

#import <AppKit/AppKit.h>
#import <Carbon/Carbon.h>
#import <Cocoa/Cocoa.h>
#import <ServiceManagement/ServiceManagement.h>
#include <libproc.h>
#include <sys/proc_info.h>
#import "AppDelegate.h"
#import "SettingsWindowController.h"
#import "OpenKeyManager.h"
#import "AppUpdater.h"
#import "SecureInputMonitor.h"
#import "CapsLockMonitor.h"
#import "LegacyOpenKey.h"
#import "StatusMenuController.h"
#import "AppInfo.h"
#import "AboutPanel.h"
#import "DonationWindow.h"
#import "AppPermissions.h"
#import "PermissionWindowController.h"
#import "SuggestionController.h"
#import "InputSourceGuard.h"
#import "SnippetPalette.h"
#import "SnippetStore.h"
#import "AIAssistant.h"
#import "AISettings.h"
#import "CaseBar.h"
#import "DictionaryPalette.h"
#import "DictionaryService.h"
#import "AIOllamaInstaller.h"
#import "AIOllamaRuntime.h"
#import "WordRestore.h"
#import "EnglishField.h"

AppDelegate* appDelegate;
extern void OnTableCodeChange(void);
extern void OnInputMethodChanged(void);
extern void RequestNewSession(void);
extern void OnActiveAppChanged(void);

//see document in Engine.h
int vLanguage = 1;
int vInputType = 0;
int vFreeMark = 0;
int vCodeTable = 0;
int vCheckSpelling = 1;
int vUseModernOrthography = 1;
int vQuickTelex = 0;
#define DEFAULT_SWITCH_STATUS 0x7A000206 //default option + z
int vSwitchKeyStatus = DEFAULT_SWITCH_STATUS;
int vRestoreIfWrongSpelling = 0;
int vFixRecommendBrowser = 1;
int vUseMacro = 1;
int vUseMacroInEnglishMode = 1;
int vAutoCapsMacro = 0;
int vSendKeyStepByStep = 0;
int vUseSmartSwitchKey = 1;
int vUpperCaseFirstChar = 0;
int vTempOffSpelling = 0;
int vAllowConsonantZFWJ = 0;
int vQuickStartConsonant = 0;
int vQuickEndConsonant = 0;
int vRememberCode = 1; //new on version 2.0
int vOtherLanguage = 1; //new on version 2.0
int vTempOffOpenKey = 0; //new on version 2.0

int vShowIconOnDock = 0; //new on version 2.0

int vPerformLayoutCompat = 0;

//beta feature
int vFixChromiumBrowser = 0; //new on version 2.0

extern int convertToolHotKey;
extern bool convertToolDontAlertWhenCompleted;

@interface AppDelegate ()

@end


@implementation AppDelegate {
    SettingsWindowController *_settingsWC;
    NSWindowController *_macroWC;
    NSWindowController *_convertWC;
    PermissionWindowController *_permissionWC;
    
    StatusMenuController *_statusMenu;
}

//The window that gets the permissions granted, then starts the keyboard hook on its own.
-(void)showPermissionWindow {
    if (_permissionWC == nil) {
        _permissionWC = [[PermissionWindowController alloc] initWithReadyHandler:^{
            [self keyboardHookDidStart];
        }];
    }
    [_permissionWC present];
}

//Starts the keyboard hook if the permissions are there, otherwise asks for them.
-(void)startKeyboardHook {
    if ([AppPermissions allGranted] && [OpenKeyManager initEventTap]) {
        [self keyboardHookDidStart];
    } else {
        [self showPermissionWindow];
    }
}

-(void)keyboardHookDidStart {
    [self setQuickConvertString]; //also takes the "permission needed" notice off the menu
}

- (void)applicationDidFinishLaunching:(NSNotification *)aNotification {
    appDelegate = self;
    
    [LegacyOpenKey importSettingsIfNeeded];
    [SuggestionController registerDefaults]; //the Settings window may show them before the suggestion bar starts
    [InputSourceGuard registerDefaults];
    [SnippetPalette registerDefaults];
    [SnippetPalette start];
    [WordRestore registerDefaults];
    [WordRestore migrateSettings]; //before the typing engine reads its settings
    [WordRestore start];
    [AISettings registerDefaults];
    [AISettings start];
    [CaseBar registerDefaults];
    [DictionaryService registerDefaults];
    [CapsLockMonitor registerDefaults]; //the Settings window may show it before the monitor starts
    [CaseBar start];
    [DictionaryService start];
    [AppUpdater registerDefaults]; //the Settings window may show it before the first check
    [AIAssistant setSettingsHandler:^{ [self onAISettingsSelected]; }];
    //a download of Ollama that was cut by quitting leaves its working folder behind
    [AIOllamaInstaller removeLeftoversInWorkDirectory:[[[NSFileManager defaultManager] URLsForDirectory:NSApplicationSupportDirectory inDomains:NSUserDomainMask].firstObject
                                                       URLByAppendingPathComponent:VOK_DATA_DIR_NAME isDirectory:YES]];
    
    [self registerSupportedNotification];
    
    //set quick tooltip
    [[NSUserDefaults standardUserDefaults] setObject: [NSNumber numberWithInt: 50]
                                              forKey: @"NSInitialToolTipDelay"];
    
    //check whether this app has been launched before that or not
    //Only check instances owned by current user (for multi-user/Fast User Switching support)
    uid_t currentUID = getuid();
    NSArray<NSRunningApplication *>* runningApps = [[NSWorkspace sharedWorkspace] runningApplications];
    pid_t myPID = [[NSProcessInfo processInfo] processIdentifier];
    BOOL alreadyRunning = NO;

    for (NSRunningApplication *app in runningApps) {
        if ([app.bundleIdentifier isEqualToString:OPENKEY_BUNDLE] &&
            app.processIdentifier != myPID) {
            pid_t pid = app.processIdentifier;
            struct proc_bsdinfo proc;
            int size = proc_pidinfo(pid, PROC_PIDTBSDINFO, 0, &proc, sizeof(proc));
            if (size == sizeof(proc) && proc.pbi_uid == currentUID) {
                alreadyRunning = YES;
                break;
            }
        }
    }

    if (alreadyRunning) {
        [NSApp terminate:nil];
        return;
    }
    
    vShowIconOnDock = (int)[[NSUserDefaults standardUserDefaults] integerForKey:@"vShowIconOnDock"];
    if (vShowIconOnDock)
        [NSApp setActivationPolicy: NSApplicationActivationPolicyRegular];
    
    if (vSwitchKeyStatus & 0x8000)
        NSBeep();

    _statusMenu = [[StatusMenuController alloc] init];
    //Caps Lock: the icon above turns red, a toast says so. Not tied to the event tap: it also works before the permissions are there.
    [CapsLockMonitor start];
    [self fillData]; //the engine starts from what was saved: language, typing method, code table, shortcut
    
    //init
    dispatch_async(dispatch_get_main_queue(), ^{
        [LegacyOpenKey resolveConflictIfRunning];
        [self startKeyboardHook];
        [EnglishField frontApplicationDidChange]; //VAir may already be in front, its address field focused
        
        NSInteger showui = [[NSUserDefaults standardUserDefaults] integerForKey:@"ShowUIOnStartup"];
        if (showui == 1) {
            [self onControlPanelSelected];
        }
        [self setQuickConvertString];
    });
    
    //load default config if is first launch
    if ([[NSUserDefaults standardUserDefaults] boolForKey:@"NonFirstTime"] == 0) {
        [self loadDefaultConfig];
    }
    [[NSUserDefaults standardUserDefaults] setInteger:1 forKey:@"NonFirstTime"];
    
    //look for a new version (if enabled), and install the one that was left waiting
    [OpenKeyManager startAutomaticUpdates];
    
    //correct run on startup
    NSInteger val = [[NSUserDefaults standardUserDefaults] integerForKey:@"RunOnStartup"];
    [appDelegate setRunOnStartup:val];
}

- (BOOL)applicationShouldHandleReopen:(NSApplication *)sender hasVisibleWindows:(BOOL)flag {
    [self onControlPanelSelected];
    return YES;
}

- (void)applicationWillTerminate:(NSNotification *)aNotification {
    [EnglishField stop]; //the saved language stays the person's, not the one VAir's address field asked for
    // give the keyboard back if macOS' input source was standing in for OpenKey
    [OpenKeyManager stopEventTap];
    [SuggestionController stop];
    [SnippetStore flushShared];
    [[AIOllamaRuntime shared] stopWaiting:3]; //the server of the AI on this Mac, if VOpenKey started it, quits with VOpenKey
}

-(void)setQuickConvertString {
    [_statusMenu refresh]; //the shortcut is shown on the menu item
}

-(void)loadDefaultConfig {
    vLanguage = 1; [[NSUserDefaults standardUserDefaults] setInteger:vLanguage forKey:@"InputMethod"];
    vInputType = 0; [[NSUserDefaults standardUserDefaults] setInteger:vInputType forKey:@"InputType"];
    vFreeMark = 0; [[NSUserDefaults standardUserDefaults] setInteger:vFreeMark forKey:@"FreeMark"];
    vCheckSpelling = 1; [[NSUserDefaults standardUserDefaults] setInteger:vCheckSpelling forKey:@"Spelling"];
    vCodeTable = 0; [[NSUserDefaults standardUserDefaults] setInteger:vCodeTable forKey:@"CodeTable"];
    vSwitchKeyStatus = DEFAULT_SWITCH_STATUS; [[NSUserDefaults standardUserDefaults] setInteger:vCodeTable forKey:@"SwitchKeyStatus"];
    vQuickTelex = 0; [[NSUserDefaults standardUserDefaults] setInteger:vQuickTelex forKey:@"QuickTelex"];
    vUseModernOrthography = 0; [[NSUserDefaults standardUserDefaults] setInteger:vUseModernOrthography forKey:@"ModernOrthography"];
    vRestoreIfWrongSpelling = 1; [[NSUserDefaults standardUserDefaults] setInteger:vRestoreIfWrongSpelling forKey:@"RestoreIfInvalidWord"];
    vRestoreHotKey = VOK_RESTORE_DEFAULT_HOTKEY; [[NSUserDefaults standardUserDefaults] setInteger:vRestoreHotKey forKey:@"RestoreHotKey"];
    vFixRecommendBrowser = 1; [[NSUserDefaults standardUserDefaults] setInteger:vFixRecommendBrowser forKey:@"FixRecommendBrowser"];
    vUseMacro = 1; [[NSUserDefaults standardUserDefaults] setInteger:vUseMacro forKey:@"UseMacro"];
    vUseMacroInEnglishMode = 0; [[NSUserDefaults standardUserDefaults] setInteger:vUseMacroInEnglishMode forKey:@"UseMacroInEnglishMode"];
    vSendKeyStepByStep = 0;[[NSUserDefaults standardUserDefaults] setInteger:vUseMacroInEnglishMode forKey:@"SendKeyStepByStep"];
    vUseSmartSwitchKey = 1;[[NSUserDefaults standardUserDefaults] setInteger:vUseSmartSwitchKey forKey:@"UseSmartSwitchKey"];
    vUpperCaseFirstChar = 0;[[NSUserDefaults standardUserDefaults] setInteger:vUpperCaseFirstChar forKey:@"UpperCaseFirstChar"];
    vTempOffSpelling = 0;[[NSUserDefaults standardUserDefaults] setInteger:vTempOffSpelling forKey:@"vTempOffSpelling"];
    vAllowConsonantZFWJ = 0;[[NSUserDefaults standardUserDefaults] setInteger:vAllowConsonantZFWJ forKey:@"vAllowConsonantZFWJ"];
    vQuickStartConsonant = 0;[[NSUserDefaults standardUserDefaults] setInteger:vQuickStartConsonant forKey:@"vQuickStartConsonant"];
    vQuickEndConsonant = 0;[[NSUserDefaults standardUserDefaults] setInteger:vQuickEndConsonant forKey:@"vQuickEndConsonant"];
    vRememberCode = 1;[[NSUserDefaults standardUserDefaults] setInteger:vRememberCode forKey:@"vRememberCode"];
    vOtherLanguage = 1;[[NSUserDefaults standardUserDefaults] setInteger:vOtherLanguage forKey:@"vOtherLanguage"];
    vTempOffOpenKey = 0;[[NSUserDefaults standardUserDefaults] setInteger:vTempOffOpenKey forKey:@"vTempOffOpenKey"];
    vSuggestEnabled = 0;[[NSUserDefaults standardUserDefaults] setInteger:vSuggestEnabled forKey:@"SuggestionEnabled"];
    vSuggestNextWord = 1;[[NSUserDefaults standardUserDefaults] setInteger:vSuggestNextWord forKey:@"SuggestionNextWord"];
    vSuggestLearn = 1;[[NSUserDefaults standardUserDefaults] setInteger:vSuggestLearn forKey:@"SuggestionLearn"];
    vSuggestCompounds = 1;[[NSUserDefaults standardUserDefaults] setInteger:vSuggestCompounds forKey:@"SuggestionCompounds"];
    vSuggestTabAccepts = 1;[[NSUserDefaults standardUserDefaults] setInteger:vSuggestTabAccepts forKey:@"SuggestionTab"];
    vMacroConfirm = 1;[[NSUserDefaults standardUserDefaults] setInteger:vMacroConfirm forKey:@"MacroConfirm"];
    [SuggestionController reloadSettings];
    vForceABC = 1;[[NSUserDefaults standardUserDefaults] setInteger:vForceABC forKey:@"ForceABCWhenVietnamese"];
    [InputSourceGuard enforce];
    vSnippetsEnabled = 1;[[NSUserDefaults standardUserDefaults] setInteger:vSnippetsEnabled forKey:@"SnippetsEnabled"];
    vSnippetHotKey = VOK_SNIPPET_DEFAULT_HOTKEY;[[NSUserDefaults standardUserDefaults] setInteger:vSnippetHotKey forKey:@"SnippetHotKey"];
    [AISettings resetToDefaults]; //the keys stay in the keychain
    vCaseBarAuto = 1;[[NSUserDefaults standardUserDefaults] setInteger:vCaseBarAuto forKey:@"CaseBarAuto"];
    vCaseBarHotKey = VOK_CASEBAR_DEFAULT_HOTKEY;[[NSUserDefaults standardUserDefaults] setInteger:vCaseBarHotKey forKey:@"CaseBarHotKey"];
    [DictionaryService saveHotKey:VOK_DICTIONARY_DEFAULT_HOTKEY];
    vShowIconOnDock = 0;[[NSUserDefaults standardUserDefaults] setInteger:vShowIconOnDock forKey:@"vShowIconOnDock"];
    vFixChromiumBrowser = 0;[[NSUserDefaults standardUserDefaults] setInteger:vFixChromiumBrowser forKey:@"vFixChromiumBrowser"];
    vPerformLayoutCompat = 0;[[NSUserDefaults standardUserDefaults] setInteger:vPerformLayoutCompat forKey:@"vPerformLayoutCompat"];

    [[NSUserDefaults standardUserDefaults] setInteger:1 forKey:@"GrayIcon"];
    [[NSUserDefaults standardUserDefaults] setInteger:1 forKey:@"RunOnStartup"];
    [[NSUserDefaults standardUserDefaults] setBool:YES forKey:@"AutoInstallUpdates"];

    [self fillData];
    [_settingsWC reload];
}

-(void)setRunOnStartup:(BOOL)val {
    SMAppService* service = [SMAppService mainAppService];
    NSError* error = nil;
    //this runs on every refresh of the settings, only talk to macOS when something has to change
    if (val && service.status != SMAppServiceStatusEnabled && service.status != SMAppServiceStatusRequiresApproval) {
        if (![service registerAndReturnError:&error])
            NSLog(@"Could not add %@ to the login items: %@", VOK_APP_NAME, error);
    } else if (!val && (service.status == SMAppServiceStatusEnabled || service.status == SMAppServiceStatusRequiresApproval)) {
        if (![service unregisterAndReturnError:&error])
            NSLog(@"Could not remove %@ from the login items: %@", VOK_APP_NAME, error);
    }
}

-(void)setGrayIcon:(BOOL)val {
    [self fillData];
}

-(void)showIconOnDock:(BOOL)val {
    [NSApp setActivationPolicy: val ? NSApplicationActivationPolicyRegular : NSApplicationActivationPolicyAccessory];
}

//Brings the globals the engine reads, and the menu, in line with the saved settings.
- (void) fillData {
    //fill data
    NSInteger intInputMethod = [[NSUserDefaults standardUserDefaults] integerForKey:@"InputMethod"];
    vLanguage = (int)intInputMethod;
    
    NSInteger intInputType = [[NSUserDefaults standardUserDefaults] integerForKey:@"InputType"];
    vInputType = (int)intInputType;
    
    NSInteger intSwitchKeyStatus = [[NSUserDefaults standardUserDefaults] integerForKey:@"SwitchKeyStatus"];
    vSwitchKeyStatus = (int)intSwitchKeyStatus;
    if (vSwitchKeyStatus == 0)
        vSwitchKeyStatus = DEFAULT_SWITCH_STATUS;
    
    NSInteger intCode = [[NSUserDefaults standardUserDefaults] integerForKey:@"CodeTable"];
    vCodeTable = (int)intCode;
    
    [_statusMenu refresh];
    
    //
    NSInteger intRunOnStartup = [[NSUserDefaults standardUserDefaults] integerForKey:@"RunOnStartup"];
    [self setRunOnStartup:intRunOnStartup ? YES : NO];

}

-(void)onImputMethodChanged:(BOOL)willNotify {
    NSInteger intInputMethod = [[NSUserDefaults standardUserDefaults] integerForKey:@"InputMethod"];
    if (intInputMethod == 0)
        intInputMethod = 1;
    else
        intInputMethod = 0;
    vLanguage = (int)intInputMethod;
    [[NSUserDefaults standardUserDefaults] setInteger:intInputMethod forKey:@"InputMethod"];

    [self fillData];
    [_settingsWC reload];
    
    if (willNotify)
        OnInputMethodChanged();
    [InputSourceGuard enforce]; //typing Vietnamese now: macOS must not be doing it too
}

#pragma mark -StatusBar menu action
- (void)onInputMethodSelected {
    [self onImputMethodChanged:YES];
}

- (void)onInputTypeSelectedIndex:(int)index {
    [[NSUserDefaults standardUserDefaults] setInteger:index forKey:@"InputType"];
    vInputType = index;
    [self fillData];
    [_settingsWC reload];
}

- (void)onCodeTableChanged:(int)index {
    [[NSUserDefaults standardUserDefaults] setInteger:index forKey:@"CodeTable"];
    vCodeTable = index;
    [self fillData];
    [_settingsWC reload];
    OnTableCodeChange();
}

-(void)onConvertTool {
    if (_convertWC == nil) {
        _convertWC = [[NSStoryboard storyboardWithName:@"Main" bundle:nil] instantiateControllerWithIdentifier:@"ConvertWindow"];
    }
    //[OpenKeyManager showDockIcon:YES];
    if ([_convertWC.window isVisible])
        return;
    [_convertWC.window makeKeyAndOrderFront:nil];
    [_convertWC.window setLevel:NSFloatingWindowLevel];
}

-(void)onQuickConvert {
    if ([OpenKeyManager quickConvert]) {
        if (!convertToolDontAlertWhenCompleted) {
            [OpenKeyManager showMessage: nil message:@"Chuyển mã thành công!" subMsg:@"Kết quả đã được lưu trong clipboard."];
        }
    } else {
        [OpenKeyManager showMessage: nil message:@"Không có dữ liệu trong clipboard!" subMsg:@"Hãy sao chép một đoạn text để chuyển đổi!"];
    }
}

-(void) onControlPanelSelected {
    if (_settingsWC == nil) {
        _settingsWC = [[SettingsWindowController alloc] init];
    }
    [_settingsWC show];
}

-(void)refreshMenu {
    [_statusMenu refresh];
}

-(void) onMacroSelected {
    if (_macroWC == nil) {
        _macroWC = [[NSStoryboard storyboardWithName:@"Main" bundle:nil] instantiateControllerWithIdentifier:@"MacroWindow"];
    }
    //[OpenKeyManager showDockIcon:YES];
    if ([_macroWC.window isVisible])
        return;
    
    [_macroWC.window makeKeyAndOrderFront:nil];
    [_macroWC.window setLevel:NSFloatingWindowLevel];
}

-(void)onAISettingsSelected {
    if (_settingsWC == nil) {
        _settingsWC = [[SettingsWindowController alloc] init];
    }
    [_settingsWC showTabTitled:@"AI"];
}

-(void) onAboutSelected {
    [AboutPanel show];
}

-(void)onDonateSelected {
    [DonationWindow show];
}

#pragma mark -Short key event
-(void)onSwitchLanguage {
    [self onInputMethodSelected];
    [_settingsWC reload];
}

#pragma mark Reset OpenKey after mac computer awake
-(void)receiveWakeNote: (NSNotification*)note {
    [OpenKeyManager initEventTap];
}

-(void)receiveSleepNote: (NSNotification*)note {
    [OpenKeyManager stopEventTap];
}

-(void)receiveActiveSpaceChanged: (NSNotification*)note {
    RequestNewSession();
}

-(void)activeAppChanged: (NSNotification*)note {
    //an English field gives Vietnamese back first, so Smart Switch Key never takes the next app for an English one
    [EnglishField frontApplicationWillChange];
    if (vUseSmartSwitchKey && [OpenKeyManager isInited]) {
        OnActiveAppChanged();
    }
    [EnglishField frontApplicationDidChange];
}

-(void)registerSupportedNotification {
    [[[NSWorkspace sharedWorkspace] notificationCenter] addObserver: self
                                                           selector: @selector(receiveWakeNote:)
                                                               name: NSWorkspaceDidWakeNotification object: NULL];
    
    [[[NSWorkspace sharedWorkspace] notificationCenter] addObserver: self
                                                           selector: @selector(receiveSleepNote:)
                                                               name: NSWorkspaceWillSleepNotification object: NULL];
    
    [[[NSWorkspace sharedWorkspace] notificationCenter] addObserver: self
                                                           selector: @selector(receiveActiveSpaceChanged:)
                                                               name: NSWorkspaceActiveSpaceDidChangeNotification object: NULL];
    
    [[[NSWorkspace sharedWorkspace] notificationCenter] addObserver: self
                                                           selector: @selector(activeAppChanged:)
                                                               name: NSWorkspaceDidActivateApplicationNotification object: NULL];
}
@end

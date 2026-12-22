//
//  ConvertToolViewController.mm
//  OpenKey
//
//  Created by Tuyen on 9/4/19.
//  Copyright © 2019 Tuyen Mai. All rights reserved.
//

#import "AppDelegate.h"
#import "ConvertToolViewController.h"
#import "OpenKeyManager.h"
#import "ConvertTool.h"
#import "VOKUI.h"
#import "ShortcutRecorder.h"
#import "ShortcutConflicts.h"

extern AppDelegate* appDelegate;
extern int vSwitchKeyStatus;

@interface ConvertToolViewController () {
    ShortcutRecorder* _shortcutRecorder;
}

@end

@implementation ConvertToolViewController

- (void)viewDidLoad {
    [super viewDidLoad];

    self.SHotKey.Parent = self;
    [self fillData];
    [self installShortcutRecorder];
    [self styleButtons];
}

- (void)viewWillAppear {
    [super viewWillAppear];
    [self reloadShortcut];
}

- (void)reloadShortcut {
    if (_shortcutRecorder != nil)
        _shortcutRecorder.value = convertToolHotKey;
}

//The quick convert shortcut is recorded by pressing it, as the language switch is in the Settings window. The four
//check boxes and the text field of the storyboard are replaced by it, in the same place.
-(void)installShortcutRecorder {
    NSRect first = self.SControl.frame, last = self.SHotKey.frame;
    ShortcutRecorder* recorder = [[ShortcutRecorder alloc] init];
    _shortcutRecorder = recorder;
    recorder.translatesAutoresizingMaskIntoConstraints = YES;
    recorder.frame = NSMakeRect(first.origin.x, NSMidY(last) - NSHeight(recorder.frame) / 2,
                                NSWidth(recorder.frame), NSHeight(recorder.frame));
    recorder.autoresizingMask = NSViewMaxXMargin | NSViewMinYMargin;
    recorder.value = convertToolHotKey;
    recorder.toolTip = @"Bấm vào ô rồi nhấn phím tắt mới. Cũng có thể chỉ giữ hai phím bổ trợ, ví dụ ⌃⇧, rồi thả ra. Xóa để bỏ phím tắt.";
    recorder.conflict = ^NSString*(int data) {
        return VOKShortcutConflict(data, VOKShortcutOwnerConvert);
    };
    recorder.onChange = ^(int data) {
        convertToolHotKey = data;
        [[NSUserDefaults standardUserDefaults] setInteger:convertToolHotKey forKey:@"convertToolHotKey"];
        [appDelegate setQuickConvertString];
    };
    for (NSView* old in @[self.SControl, self.SOption, self.SCommand, self.SShift, self.SHotKey])
        old.hidden = YES;
    [self.SControl.superview addSubview:recorder];
}

//Buttons in the look of macOS. Push buttons carry text only (a symbol is for a button that has no title, like the
//swap button); the main action is the default button in the accent colour, and the pair sits at the bottom right with
//the main action last, the way every dialog of macOS does it.
-(void)styleButtons {
    VOKSetButtonSymbol(self.ReverseCode, @"arrow.left.arrow.right", 13);
    self.ReverseCode.toolTip = @"Đổi chỗ bảng mã nguồn và đích";

    NSButton* convert = VOKFindButton(self.view, @selector(onConvertButton:));
    NSButton* close = VOKFindButton(self.view, @selector(onOKButton:));
    convert.keyEquivalent = @"\r";
    close.keyEquivalent = @"\033";

    const CGFloat margin = 20, gap = 12, minWidth = 84, height = 22;
    CGFloat right = NSWidth(self.view.bounds) - margin;
    for (NSButton* button in @[convert, close]) { //right to left
        button.controlSize = NSControlSizeRegular;
        button.font = [NSFont systemFontOfSize:13];
        [button sizeToFit];
        CGFloat width = MAX(minWidth, NSWidth(button.frame));
        button.autoresizingMask = NSViewMinXMargin | NSViewMaxYMargin;
        button.frame = NSMakeRect(right - width, margin, width, height);
        right -= width + gap;
    }
}

-(void)fillData {
    NSArray* codeData = [OpenKeyManager getTableCodes];
    [self.FromCode removeAllItems];
    [self.FromCode addItemsWithTitles:codeData];
    [self.ToCode removeAllItems];
    [self.ToCode addItemsWithTitles:codeData];
    
    self.AlertWhenComplete.state = !convertToolDontAlertWhenCompleted ? NSControlStateValueOn : NSControlStateValueOff;
    
    self.ToAllCaps.state = convertToolToAllCaps ? NSControlStateValueOn : NSControlStateValueOff;
    self.ToNonCaps.state = convertToolToAllNonCaps ? NSControlStateValueOn : NSControlStateValueOff;
    self.ToCapsFirstLetter.state = convertToolToCapsFirstLetter ? NSControlStateValueOn : NSControlStateValueOff;
    self.ToCapsCharEachWord.state = convertToolToCapsEachWord ? NSControlStateValueOn : NSControlStateValueOff;
    
    self.ToRemoveSign.state = convertToolRemoveMark ? NSControlStateValueOn : NSControlStateValueOff;
    
    [self.FromCode selectItemAtIndex:convertToolFromCode];
    [self.ToCode selectItemAtIndex:convertToolToCode];
    
    self.SControl.state = (convertToolHotKey & 0x100) ? NSControlStateValueOn : NSControlStateValueOff;
    self.SOption.state = (convertToolHotKey & 0x200) ? NSControlStateValueOn : NSControlStateValueOff;
    self.SCommand.state = (convertToolHotKey & 0x400) ? NSControlStateValueOn : NSControlStateValueOff;
    self.SShift.state = (convertToolHotKey & 0x800) ? NSControlStateValueOn : NSControlStateValueOff;
    [self.SHotKey setTextByChar:((convertToolHotKey>>24) & 0xFF)];
}

-(void)turnOffAllOption {
    convertToolToAllCaps = false;
    [[NSUserDefaults standardUserDefaults] setInteger:convertToolToAllCaps forKey:@"convertToolToAllCaps"];
    convertToolToAllNonCaps = false;
    [[NSUserDefaults standardUserDefaults] setInteger:convertToolToAllNonCaps forKey:@"convertToolToAllNonCaps"];
    convertToolToCapsFirstLetter = false;
    [[NSUserDefaults standardUserDefaults] setInteger:convertToolToCapsFirstLetter forKey:@"convertToolToCapsFirstLetter"];
    convertToolToCapsEachWord = false;
    [[NSUserDefaults standardUserDefaults] setInteger:convertToolToCapsEachWord forKey:@"convertToolToCapsEachWord"];
}

- (IBAction)onAlertWhenCompleted:(NSButton *)sender {
    NSInteger val = [self setCustomValue:sender keyToSet:@"convertToolDontAlertWhenCompleted"];
    convertToolDontAlertWhenCompleted = (int)!val;
}

- (IBAction)onToAllCaps:(NSButton *)sender {
    [self turnOffAllOption];
    NSInteger val = [self setCustomValue:sender keyToSet:@"convertToolToAllCaps"];
    convertToolToAllCaps = (int)val;
    [self fillData];
}

- (IBAction)onToNonCaps:(NSButton *)sender {
    [self turnOffAllOption];
    NSInteger val = [self setCustomValue:sender keyToSet:@"convertToolToAllNonCaps"];
    convertToolToAllNonCaps = (int)val;
    [self fillData];
}

- (IBAction)onToCapsFirstLetter:(NSButton *)sender {
    [self turnOffAllOption];
    NSInteger val = [self setCustomValue:sender keyToSet:@"convertToolToCapsFirstLetter"];
    convertToolToCapsFirstLetter = (int)val;
    [self fillData];
}

- (IBAction)onToCapsCharEachWord:(NSButton *)sender {
    [self turnOffAllOption];
    NSInteger val = [self setCustomValue:sender keyToSet:@"convertToolToCapsEachWord"];
    convertToolToCapsEachWord = (int)val;
    [self fillData];
}

- (IBAction)onToRemoveSign:(NSButton *)sender {
    NSInteger val = [self setCustomValue:sender keyToSet:@"convertToolRemoveMark"];
    convertToolRemoveMark = (int)val;
}

- (IBAction)onFromCodeSelected:(NSPopUpButton *)sender {
    convertToolFromCode = [self.FromCode indexOfSelectedItem];
    [[NSUserDefaults standardUserDefaults] setInteger:convertToolFromCode forKey:@"convertToolFromCode"];
}

- (IBAction)onToCodeSelected:(NSPopUpButton *)sender {
    convertToolToCode = [self.ToCode indexOfSelectedItem];
    [[NSUserDefaults standardUserDefaults] setInteger:convertToolToCode forKey:@"convertToolToCode"];
}

- (NSInteger)setCustomValue:(NSButton*)sender keyToSet:(NSString*) key {
    NSInteger val = 0;
    if (sender.state == NSControlStateValueOn) {
        val = 1;
    } else {
        val = 0;
    }
    if (key != nil)
        [[NSUserDefaults standardUserDefaults] setInteger:val forKey:key];
    return val;
}

- (IBAction)onReverseCode:(id)sender {
    NSInteger code = [self.ToCode indexOfSelectedItem];
    [self.ToCode selectItemAtIndex:[self.FromCode indexOfSelectedItem]];
    [self.FromCode selectItemAtIndex:code];
    convertToolFromCode = [self.FromCode indexOfSelectedItem];
    convertToolToCode = [self.ToCode indexOfSelectedItem];
    [[NSUserDefaults standardUserDefaults] setInteger:convertToolFromCode forKey:@"convertToolFromCode"];
    [[NSUserDefaults standardUserDefaults] setInteger:convertToolToCode forKey:@"convertToolToCode"];
}

- (IBAction)onSControl:(NSButton *)sender {
    NSInteger val = sender.state == NSControlStateValueOn ? 1 : 0;
    convertToolHotKey &= (~0x100);
    convertToolHotKey |= val << 8;
    [[NSUserDefaults standardUserDefaults] setInteger:convertToolHotKey forKey:@"convertToolHotKey"];
    [appDelegate setQuickConvertString];
}

- (IBAction)onSOption:(NSButton *)sender {
    NSInteger val = sender.state == NSControlStateValueOn ? 1 : 0;
    convertToolHotKey &= (~0x200);
    convertToolHotKey |= val << 9;
    [[NSUserDefaults standardUserDefaults] setInteger:convertToolHotKey forKey:@"convertToolHotKey"];
    [appDelegate setQuickConvertString];
}

- (IBAction)onSCommand:(NSButton *)sender {
    NSInteger val = sender.state == NSControlStateValueOn ? 1 : 0;
    convertToolHotKey &= (~0x400);
    convertToolHotKey |= val << 10;
    [[NSUserDefaults standardUserDefaults] setInteger:convertToolHotKey forKey:@"convertToolHotKey"];
    [appDelegate setQuickConvertString];
}

- (IBAction)onSShift:(NSButton *)sender {
    NSInteger val = sender.state == NSControlStateValueOn ? 1 : 0;
    convertToolHotKey &= (~0x800);
    convertToolHotKey |= val << 11;
    [[NSUserDefaults standardUserDefaults] setInteger:convertToolHotKey forKey:@"convertToolHotKey"];
    [appDelegate setQuickConvertString];
}

-(void)onMyTextFieldKeyChange:(unsigned short)keyCode character:(unsigned short)character {
    convertToolHotKey &= 0xFFFFFF00;
    convertToolHotKey |= keyCode;
    convertToolHotKey &= 0x00FFFFFF;
    convertToolHotKey |= ((unsigned int)character<<24);
    [[NSUserDefaults standardUserDefaults] setInteger:convertToolHotKey forKey:@"convertToolHotKey"];
    [appDelegate setQuickConvertString];
}

- (IBAction)onConvertButton:(id)sender {
    if ([OpenKeyManager quickConvert]) {
        if (!convertToolDontAlertWhenCompleted) {
            [OpenKeyManager showMessage: self.view.window message:@"Chuyển mã thành công!" subMsg:@"Kết quả đã được lưu trong clipboard."];
        }
    } else {
        [OpenKeyManager showMessage: self.view.window message:@"Không có dữ liệu trong clipboard!" subMsg:@"Hãy sao chép một đoạn text để chuyển đổi!"];
    }
}

- (IBAction)onOKButton:(id)sender {
    [self.view.window close];
}


@end

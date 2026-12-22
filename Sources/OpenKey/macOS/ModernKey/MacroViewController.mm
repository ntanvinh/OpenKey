//
//  MacroViewController.mm
//  OpenKey
//
//  Created by Tuyen on 8/4/19.
//  Copyright © 2019 Tuyen Mai. All rights reserved.
//

#import "VOKUI.h"
#import "MacroPresets.h"
#import "MacroViewController.h"
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>
#include "Engine.h"

#define MACRO_ADD_TEXT @"Thêm"
#define MACRO_EDIT_TEXT @"Sửa"

static NSString* FoldVietnamese(NSString* text) {
    if (text.length == 0)
        return @"";
    NSString* folded = [text stringByFoldingWithOptions:NSCaseInsensitiveSearch | NSDiacriticInsensitiveSearch locale:nil];
    folded = [folded stringByReplacingOccurrencesOfString:@"đ" withString:@"d"];
    folded = [folded stringByReplacingOccurrencesOfString:@"Đ" withString:@"d"];
    return folded;
}

@interface VOKMacroWindow : NSWindow
@end

@implementation VOKMacroWindow
-(BOOL)performKeyEquivalent:(NSEvent*)event {
    NSEventModifierFlags flags = event.modifierFlags & NSEventModifierFlagDeviceIndependentFlagsMask;
    if (flags == NSEventModifierFlagCommand && [event.charactersIgnoringModifiers.lowercaseString isEqualToString:@"w"]) {
        [self performClose:nil];
        return YES;
    }
    return [super performKeyEquivalent:event];
}
@end

@interface MacroViewController ()
@end

@implementation MacroViewController {
    vector<vector<Uint32>> keys;
    vector<string> macroText;
    vector<string> macroContent;
    vector<size_t> filteredIndices;

    NSTableView* _tableViewStrong;
    NSTextField* _macroNameStrong;
    NSTextField* _macroContentStrong;
    NSButton* _buttonAddStrong;
    NSButton* _buttonDelete;
    NSButton* _autoCapsStrong;
    NSSearchField* _searchField;
    NSTextField* _countLabel;
    NSTextField* _emptyLabel;
}

+(NSWindowController*)createWindowController {
    MacroViewController* vc = [[MacroViewController alloc] init];
    NSRect frame = NSMakeRect(0, 0, 640, 520);
    VOKMacroWindow* window = [[VOKMacroWindow alloc] initWithContentRect:frame
                                                               styleMask:NSWindowStyleMaskTitled |
                                                                         NSWindowStyleMaskClosable |
                                                                         NSWindowStyleMaskMiniaturizable |
                                                                         NSWindowStyleMaskResizable
                                                                 backing:NSBackingStoreBuffered
                                                                   defer:NO];
    window.title = @"Bảng gõ tắt";
    window.minSize = NSMakeSize(560, 440);
    window.contentViewController = vc;
    [window center];
    return [[NSWindowController alloc] initWithWindow:window];
}

-(void)loadView {
    NSView* root = [[NSView alloc] initWithFrame:NSMakeRect(0, 0, 640, 520)];
    root.translatesAutoresizingMaskIntoConstraints = YES;
    self.view = root;

    // Input card: abbreviation + replacement + Add/Delete buttons
    _macroNameStrong = [[NSTextField alloc] init];
    _macroNameStrong.placeholderString = @"Từ viết tắt (vd: k)";
    _macroNameStrong.delegate = self;
    _macroNameStrong.translatesAutoresizingMaskIntoConstraints = NO;
    [_macroNameStrong.widthAnchor constraintEqualToConstant:140].active = YES;
    self.macroName = _macroNameStrong;

    _macroContentStrong = [[NSTextField alloc] init];
    _macroContentStrong.placeholderString = @"Nội dung đầy đủ (vd: không)";
    _macroContentStrong.delegate = self;
    _macroContentStrong.translatesAutoresizingMaskIntoConstraints = NO;
    [_macroContentStrong setContentHuggingPriority:1 forOrientation:NSLayoutConstraintOrientationHorizontal];
    self.macroContent = _macroContentStrong;

    _buttonAddStrong = [NSButton buttonWithTitle:MACRO_ADD_TEXT target:self action:@selector(onAddMacro:)];
    _buttonAddStrong.bezelStyle = NSBezelStyleRounded;
    _buttonAddStrong.keyEquivalent = @"\r";
    _buttonAddStrong.translatesAutoresizingMaskIntoConstraints = NO;
    self.buttonAdd = _buttonAddStrong;

    _buttonDelete = [NSButton buttonWithTitle:@"Xoá" target:self action:@selector(onDeleteMacro:)];
    _buttonDelete.bezelStyle = NSBezelStyleRounded;
    _buttonDelete.hasDestructiveAction = YES;
    _buttonDelete.enabled = NO;
    _buttonDelete.translatesAutoresizingMaskIntoConstraints = NO;

    NSStackView* editRow = [NSStackView stackViewWithViews:@[_macroNameStrong, _macroContentStrong, _buttonAddStrong, _buttonDelete]];
    editRow.orientation = NSUserInterfaceLayoutOrientationHorizontal;
    editRow.alignment = NSLayoutAttributeCenterY;
    editRow.spacing = 8;
    editRow.edgeInsets = NSEdgeInsetsMake(10, 12, 10, 12);
    editRow.translatesAutoresizingMaskIntoConstraints = NO;
    NSView* editCard = VOKCard(editRow);

    // Search & count row
    _searchField = [[NSSearchField alloc] init];
    _searchField.placeholderString = @"Lọc theo từ viết tắt hoặc nội dung (hỗ trợ không dấu)…";
    _searchField.delegate = self;
    _searchField.translatesAutoresizingMaskIntoConstraints = NO;
    [_searchField setContentHuggingPriority:1 forOrientation:NSLayoutConstraintOrientationHorizontal];

    _countLabel = VOKLabel(@"", 12, NSFontWeightRegular, [NSColor secondaryLabelColor]);
    _countLabel.alignment = NSTextAlignmentRight;
    [_countLabel setContentCompressionResistancePriority:NSLayoutPriorityRequired forOrientation:NSLayoutConstraintOrientationHorizontal];

    NSStackView* filterRow = [NSStackView stackViewWithViews:@[_searchField, _countLabel]];
    filterRow.orientation = NSUserInterfaceLayoutOrientationHorizontal;
    filterRow.alignment = NSLayoutAttributeCenterY;
    filterRow.spacing = 10;
    filterRow.translatesAutoresizingMaskIntoConstraints = NO;

    // Table inside VOKCard
    NSScrollView* scroll = [[NSScrollView alloc] init];
    scroll.hasVerticalScroller = YES;
    scroll.autohidesScrollers = YES;
    scroll.drawsBackground = NO;
    scroll.borderType = NSNoBorder;
    scroll.translatesAutoresizingMaskIntoConstraints = NO;

    _tableViewStrong = [[NSTableView alloc] initWithFrame:NSZeroRect];
    _tableViewStrong.usesAlternatingRowBackgroundColors = YES;
    _tableViewStrong.allowsMultipleSelection = NO;
    _tableViewStrong.allowsEmptySelection = YES;
    _tableViewStrong.rowHeight = 26;
    _tableViewStrong.columnAutoresizingStyle = NSTableViewLastColumnOnlyAutoresizingStyle;
    _tableViewStrong.dataSource = self;
    _tableViewStrong.delegate = self;
    self.tableView = _tableViewStrong;

    NSTableColumn* keyCol = [[NSTableColumn alloc] initWithIdentifier:@"MacroCell"];
    keyCol.title = @"Từ viết tắt";
    keyCol.width = 160;
    keyCol.minWidth = 100;
    keyCol.maxWidth = 260;
    keyCol.editable = NO;
    [_tableViewStrong addTableColumn:keyCol];

    NSTableColumn* valCol = [[NSTableColumn alloc] initWithIdentifier:@"ContentCell"];
    valCol.title = @"Nội dung đầy đủ";
    valCol.width = 400;
    valCol.minWidth = 180;
    valCol.resizingMask = NSTableColumnAutoresizingMask;
    valCol.editable = NO;
    [_tableViewStrong addTableColumn:valCol];

    scroll.documentView = _tableViewStrong;

    NSView* tableContainer = [[NSView alloc] init];
    tableContainer.translatesAutoresizingMaskIntoConstraints = NO;
    [tableContainer addSubview:scroll];

    _emptyLabel = VOKLabel(@"", 13, NSFontWeightRegular, [NSColor secondaryLabelColor]);
    _emptyLabel.alignment = NSTextAlignmentCenter;
    _emptyLabel.hidden = YES;
    [tableContainer addSubview:_emptyLabel];

    [NSLayoutConstraint activateConstraints:@[
        [scroll.topAnchor constraintEqualToAnchor:tableContainer.topAnchor],
        [scroll.bottomAnchor constraintEqualToAnchor:tableContainer.bottomAnchor],
        [scroll.leadingAnchor constraintEqualToAnchor:tableContainer.leadingAnchor],
        [scroll.trailingAnchor constraintEqualToAnchor:tableContainer.trailingAnchor],
        [_emptyLabel.centerXAnchor constraintEqualToAnchor:tableContainer.centerXAnchor],
        [_emptyLabel.centerYAnchor constraintEqualToAnchor:tableContainer.centerYAnchor constant:12],
        [_emptyLabel.leadingAnchor constraintGreaterThanOrEqualToAnchor:tableContainer.leadingAnchor constant:20],
        [_emptyLabel.trailingAnchor constraintLessThanOrEqualToAnchor:tableContainer.trailingAnchor constant:-20],
    ]];

    NSView* tableCard = VOKCard(tableContainer);
    [tableCard setContentHuggingPriority:1 forOrientation:NSLayoutConstraintOrientationVertical];

    // Auto-caps option row
    _autoCapsStrong = [NSButton checkboxWithTitle:@"Tự động viết hoa theo phím tắt" target:self action:@selector(onAutoCapButton:)];
    _autoCapsStrong.translatesAutoresizingMaskIntoConstraints = NO;
    self.AutoCapsMacro = _autoCapsStrong;

    // Bottom action row
    NSButton* loadBtn = [NSButton buttonWithTitle:@"Nhập file…" target:self action:@selector(onLoadFromFile:)];
    loadBtn.bezelStyle = NSBezelStyleRounded;
    loadBtn.translatesAutoresizingMaskIntoConstraints = NO;

    NSButton* exportBtn = [NSButton buttonWithTitle:@"Xuất file…" target:self action:@selector(onExportToFile:)];
    exportBtn.bezelStyle = NSBezelStyleRounded;
    exportBtn.translatesAutoresizingMaskIntoConstraints = NO;

    NSButton* presetsBtn = [NSButton buttonWithTitle:@"Gõ tắt mẫu…" target:self action:@selector(onAddPresets:)];
    presetsBtn.bezelStyle = NSBezelStyleRounded;
    presetsBtn.toolTip = @"Thêm các từ viết tắt thông dụng của tiếng Việt";
    presetsBtn.translatesAutoresizingMaskIntoConstraints = NO;

    NSView* spacer = [[NSView alloc] init];
    [spacer setContentHuggingPriority:1 forOrientation:NSLayoutConstraintOrientationHorizontal];

    NSStackView* footerRow = [NSStackView stackViewWithViews:@[loadBtn, exportBtn, presetsBtn, spacer]];
    footerRow.orientation = NSUserInterfaceLayoutOrientationHorizontal;
    footerRow.alignment = NSLayoutAttributeCenterY;
    footerRow.spacing = 10;
    footerRow.translatesAutoresizingMaskIntoConstraints = NO;

    [root addSubview:editCard];
    [root addSubview:filterRow];
    [root addSubview:tableCard];
    [root addSubview:_autoCapsStrong];
    [root addSubview:footerRow];

    [NSLayoutConstraint activateConstraints:@[
        [editCard.topAnchor constraintEqualToAnchor:root.topAnchor constant:16],
        [editCard.leadingAnchor constraintEqualToAnchor:root.leadingAnchor constant:16],
        [editCard.trailingAnchor constraintEqualToAnchor:root.trailingAnchor constant:-16],

        [filterRow.topAnchor constraintEqualToAnchor:editCard.bottomAnchor constant:12],
        [filterRow.leadingAnchor constraintEqualToAnchor:root.leadingAnchor constant:16],
        [filterRow.trailingAnchor constraintEqualToAnchor:root.trailingAnchor constant:-16],

        [tableCard.topAnchor constraintEqualToAnchor:filterRow.bottomAnchor constant:10],
        [tableCard.leadingAnchor constraintEqualToAnchor:root.leadingAnchor constant:16],
        [tableCard.trailingAnchor constraintEqualToAnchor:root.trailingAnchor constant:-16],
        [tableCard.heightAnchor constraintGreaterThanOrEqualToConstant:200],

        [_autoCapsStrong.topAnchor constraintEqualToAnchor:tableCard.bottomAnchor constant:10],
        [_autoCapsStrong.leadingAnchor constraintEqualToAnchor:root.leadingAnchor constant:16],
        [_autoCapsStrong.trailingAnchor constraintLessThanOrEqualToAnchor:root.trailingAnchor constant:-16],

        [footerRow.topAnchor constraintEqualToAnchor:_autoCapsStrong.bottomAnchor constant:10],
        [footerRow.leadingAnchor constraintEqualToAnchor:root.leadingAnchor constant:16],
        [footerRow.trailingAnchor constraintEqualToAnchor:root.trailingAnchor constant:-16],
        [footerRow.bottomAnchor constraintEqualToAnchor:root.bottomAnchor constant:-16],
    ]];
}

-(void)viewDidLoad {
    [super viewDidLoad];
    self.AutoCapsMacro.state = vAutoCapsMacro ? NSControlStateValueOn : NSControlStateValueOff;

    [self reloadMacrosFromEngine];
    [[NSNotificationCenter defaultCenter] addObserver:self selector:@selector(macrosChanged:)
                                                 name:VOKMacrosDidChangeNotification object:nil];
}

-(void)dealloc {
    [[NSNotificationCenter defaultCenter] removeObserver:self];
}

-(void)reloadMacrosFromEngine {
    getAllMacro(keys, macroText, macroContent);
    [self applyFilter];
}

-(void)applyFilter {
    NSString* rawQuery = [_searchField.stringValue stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceAndNewlineCharacterSet]];
    NSString* foldedQuery = FoldVietnamese(rawQuery);
    filteredIndices.clear();
    for (size_t i = 0; i < macroText.size(); i++) {
        if (foldedQuery.length == 0) {
            filteredIndices.push_back(i);
            continue;
        }
        NSString* keyStr = [NSString stringWithUTF8String:macroText[i].c_str()] ?: @"";
        NSString* valStr = [NSString stringWithUTF8String:macroContent[i].c_str()] ?: @"";
        if ([FoldVietnamese(keyStr) containsString:foldedQuery] || [FoldVietnamese(valStr) containsString:foldedQuery]) {
            filteredIndices.push_back(i);
        }
    }
    [self.tableView reloadData];
    [self updateStatusAndButtons];
}

-(void)updateStatusAndButtons {
    size_t total = macroText.size();
    size_t shown = filteredIndices.size();
    NSString* rawQuery = [_searchField.stringValue stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceAndNewlineCharacterSet]];
    if (rawQuery.length > 0)
        _countLabel.stringValue = [NSString stringWithFormat:@"%zu / %zu gõ tắt", shown, total];
    else
        _countLabel.stringValue = [NSString stringWithFormat:@"%zu gõ tắt", total];

    _emptyLabel.hidden = shown > 0;
    if (total == 0) {
        _emptyLabel.stringValue = @"Chưa có từ gõ tắt nào.\nNhập từ viết tắt ở phía trên hoặc bấm “Gõ tắt mẫu…” để thêm nhanh.";
    } else if (shown == 0) {
        _emptyLabel.stringValue = [NSString stringWithFormat:@"Không tìm thấy gõ tắt khớp với “%@”.", rawQuery];
    }

    NSString* currentName = self.macroName.stringValue ?: @"";
    BOOL exists = currentName.length > 0 && hasMacro(currentName.UTF8String);
    [self.buttonAdd setTitle:exists ? MACRO_EDIT_TEXT : MACRO_ADD_TEXT];
    _buttonDelete.enabled = exists || (self.tableView.selectedRow >= 0 && (size_t)self.tableView.selectedRow < filteredIndices.size());
}

-(void)macrosChanged:(NSNotification*)notification {
    [self reloadMacrosFromEngine];
}

-(void)onAddPresets:(id)sender {
    NSUInteger total = 0, missing = 0;
    [MacroPresets countTotal:&total missing:&missing];
    NSAlert* alert = [[NSAlert alloc] init];
    if (missing == 0) {
        alert.messageText = @"Bạn đã có đủ gõ tắt phổ biến";
        alert.informativeText = [NSString stringWithFormat:@"Cả %lu gõ tắt trong bộ này đều đã có trong danh sách của bạn.", (unsigned long)total];
        [alert addButtonWithTitle:@"OK"];
        [alert beginSheetModalForWindow:self.view.window completionHandler:nil];
        return;
    }
    alert.messageText = @"Thêm gõ tắt phổ biến?";
    alert.informativeText = [NSString stringWithFormat:@"Thêm %lu gõ tắt thông dụng của tiếng Việt, ví dụ %@. Những gõ tắt bạn đã có được giữ nguyên.",
                             (unsigned long)missing, [MacroPresets examples]];
    [alert addButtonWithTitle:[NSString stringWithFormat:@"Thêm %lu gõ tắt", (unsigned long)missing]];
    [alert addButtonWithTitle:@"Hủy"];
    [alert beginSheetModalForWindow:self.view.window completionHandler:^(NSModalResponse returnCode) {
        if (returnCode == NSAlertFirstButtonReturn)
            [MacroPresets addMissing]; //the notification reloads the table
    }];
}

-(void)saveAndReload {
    vector<Byte> macroData;
    getMacroSaveData(macroData);
    NSData* _data = [NSData dataWithBytes:macroData.data() length:macroData.size()];
    NSUserDefaults *prefs = [NSUserDefaults standardUserDefaults];
    [prefs setObject:_data forKey:@"macroData"];
    [self reloadMacrosFromEngine];
}

- (IBAction)onDeleteMacro:(id)sender {
    NSString* targetName = self.macroName.stringValue ?: @"";
    NSString* targetContent = self.macroContent.stringValue ?: @"";
    NSInteger selectedRow = self.tableView.selectedRow;
    if ((targetName.length == 0 || !hasMacro(targetName.UTF8String)) &&
        selectedRow >= 0 && (size_t)selectedRow < filteredIndices.size()) {
        size_t idx = filteredIndices[(size_t)selectedRow];
        targetName = [NSString stringWithUTF8String:macroText[idx].c_str()] ?: @"";
        targetContent = [NSString stringWithUTF8String:macroContent[idx].c_str()] ?: @"";
    }
    if (targetName.length == 0 || !hasMacro(targetName.UTF8String)) {
        [self showMessage:@"Bạn hãy chọn từ cần xoá!"];
        return;
    }

    NSAlert* alert = [[NSAlert alloc] init];
    alert.alertStyle = NSAlertStyleWarning;
    alert.messageText = [NSString stringWithFormat:@"Xoá từ gõ tắt “%@”?", targetName];
    alert.informativeText = targetContent.length > 0
        ? [NSString stringWithFormat:@"Nội dung “%@” sẽ bị xoá khỏi danh sách gõ tắt.", targetContent]
        : @"Từ gõ tắt này sẽ bị xoá khỏi danh sách.";
    NSButton* cancelBtn = [alert addButtonWithTitle:@"Hủy"];
    cancelBtn.keyEquivalent = @"\033";
    NSButton* deleteBtn = [alert addButtonWithTitle:@"Xoá"];
    deleteBtn.hasDestructiveAction = YES;

    [alert beginSheetModalForWindow:self.view.window completionHandler:^(NSModalResponse returnCode) {
        if (returnCode != NSAlertSecondButtonReturn)
            return;
        string text = targetName.UTF8String;
        if (deleteMacro(text)) {
            self.macroName.stringValue = @"";
            self.macroContent.stringValue = @"";
            [self saveAndReload];
            [self.view.window makeFirstResponder:self.macroName];
        }
    }];
}

- (IBAction)onAddMacro:(id)sender {
    if ([[self.macroName stringValue] compare:@""] == 0 || [[self.macroContent stringValue] compare:@""] == 0) {
        [self showMessage:@"Bạn hãy nhập từ cần gõ tắt!"];
        return;
    }

    string text = [[self.macroName stringValue] UTF8String];
    string content = [[self.macroContent stringValue] UTF8String];

    addMacro(text, content);
    self.macroName.stringValue = @"";
    self.macroContent.stringValue = @"";
    [self saveAndReload];
    [self.view.window makeFirstResponder:self.macroName];
}

- (IBAction)onLoadFromFile:(id)sender {
    NSOpenPanel* openPanel = [NSOpenPanel openPanel];
    openPanel.message = @"Chọn file dữ liệu gõ tắt";
    openPanel.canChooseFiles = YES;
    openPanel.allowsMultipleSelection = NO;
    openPanel.canChooseDirectories = NO;
    openPanel.allowedContentTypes = @[UTTypePlainText];
    openPanel.extensionHidden = NO;
    openPanel.nameFieldStringValue = @"VOpenKeyMacro";
    if ([openPanel runModal] == NSModalResponseOK && openPanel.URL != nil) {
        NSAlert* alert = [[NSAlert alloc] init];
        [alert setMessageText:@"Nạp danh sách gõ tắt từ file"];
        [alert setInformativeText:@"Giữ lại các gõ tắt hiện có và thêm các gõ tắt trong file, hay thay thế hết bằng file?"];
        [alert addButtonWithTitle:@"Giữ lại và thêm"];
        [alert addButtonWithTitle:@"Thay thế"].hasDestructiveAction = YES;
        [alert addButtonWithTitle:@"Hủy"].keyEquivalent = @"\033";
        [alert beginSheetModalForWindow:self.view.window completionHandler:^(NSModalResponse returnCode) {
            if (returnCode == NSAlertThirdButtonReturn)
                return;
            readFromFile(openPanel.URL.path.UTF8String, returnCode == NSAlertFirstButtonReturn);
            [self saveAndReload];
        }];
    }
}

- (IBAction)onExportToFile:(id)sender {
    NSSavePanel* savePanel = [NSSavePanel savePanel];
    savePanel.canCreateDirectories = YES;
    savePanel.message = @"Chọn nơi lưu dữ liệu gõ tắt";
    savePanel.title = @"Chọn nơi lưu dữ liệu gõ tắt";
    savePanel.allowedContentTypes = @[UTTypePlainText];
    savePanel.extensionHidden = NO;
    savePanel.nameFieldStringValue = @"VOpenKeyMacro";
    if ([savePanel runModal] == NSModalResponseOK && savePanel.URL != nil) {
        saveToFile(savePanel.URL.path.UTF8String);
    }
}

- (void)showMessage:(NSString*)msg {
    NSAlert* alert = [[NSAlert alloc] init];
    [alert setInformativeText:msg];
    [alert addButtonWithTitle:@"OK"];
    [alert setMessageText:@"Gõ tắt"];
    [alert beginSheetModalForWindow:self.view.window completionHandler:nil];
}

- (void)controlTextDidChange:(NSNotification *)notification {
    id obj = notification.object;
    if (obj == _searchField) {
        [self applyFilter];
    } else if (obj == self.macroName) {
        [self updateStatusAndButtons];
    }
}

- (IBAction)onAutoCapButton:(NSButton *)sender {
    NSInteger val = sender.state == NSControlStateValueOn ? 1 : 0;
    vAutoCapsMacro = (int)val;
    [[NSUserDefaults standardUserDefaults] setInteger:vAutoCapsMacro forKey:@"vAutoCapsMacro"];
}

#pragma mark TableView

- (NSInteger)numberOfRowsInTableView:(NSTableView *)tableView {
    return (NSInteger)filteredIndices.size();
}

- (nullable NSView *)tableView:(NSTableView *)tableView viewForTableColumn:(nullable NSTableColumn *)tableColumn row:(NSInteger)row {
    if (row < 0 || (size_t)row >= filteredIndices.size())
        return nil;
    size_t idx = filteredIndices[(size_t)row];
    NSString* cellId = tableColumn.identifier;
    NSTableCellView* cell = [tableView makeViewWithIdentifier:cellId owner:self];
    if (cell == nil) {
        cell = [[NSTableCellView alloc] initWithFrame:NSMakeRect(0, 0, tableColumn.width, 26)];
        cell.identifier = cellId;
        NSTextField* tf = [NSTextField labelWithString:@""];
        tf.lineBreakMode = NSLineBreakByTruncatingTail;
        tf.usesSingleLineMode = YES;
        tf.font = [cellId isEqualToString:@"MacroCell"]
            ? [NSFont monospacedSystemFontOfSize:12.5 weight:NSFontWeightMedium]
            : [NSFont systemFontOfSize:13 weight:NSFontWeightRegular];
        tf.translatesAutoresizingMaskIntoConstraints = NO;
        [cell addSubview:tf];
        cell.textField = tf;
        [NSLayoutConstraint activateConstraints:@[
            [tf.leadingAnchor constraintEqualToAnchor:cell.leadingAnchor constant:6],
            [tf.trailingAnchor constraintEqualToAnchor:cell.trailingAnchor constant:-6],
            [tf.centerYAnchor constraintEqualToAnchor:cell.centerYAnchor],
        ]];
    }
    if ([cellId isEqualToString:@"MacroCell"]) {
        cell.textField.stringValue = [NSString stringWithUTF8String:macroText[idx].c_str()] ?: @"";
    } else {
        cell.textField.stringValue = [NSString stringWithUTF8String:macroContent[idx].c_str()] ?: @"";
    }
    return cell;
}

- (void)tableViewSelectionDidChange:(NSNotification *)notification {
    NSInteger row = self.tableView.selectedRow;
    if (row >= 0 && (size_t)row < filteredIndices.size()) {
        size_t idx = filteredIndices[(size_t)row];
        self.macroName.stringValue = [NSString stringWithUTF8String:macroText[idx].c_str()] ?: @"";
        self.macroContent.stringValue = [NSString stringWithUTF8String:macroContent[idx].c_str()] ?: @"";
    }
    [self updateStatusAndButtons];
}

@end

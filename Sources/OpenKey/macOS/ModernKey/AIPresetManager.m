//
//  AIPresetManager.m
//  VOpenKey
//

#import "AIPresetManager.h"
#import "VOKUI.h"

static const CGFloat kListWidth = 210;
static const CGFloat kMargin = 20;

//Takes the keyboard without making the application active, like the AI window it is a sheet of; ⎋ closes it
@interface AIPresetPanel : NSPanel
@property (nonatomic, copy) void (^onCancel)(void);
@end

@implementation AIPresetPanel
-(BOOL)canBecomeKeyWindow { return YES; }
-(void)cancelOperation:(id)sender {
    if (self.onCancel != nil)
        self.onCancel();
}
@end

@interface AIPresetManager () <NSTableViewDataSource, NSTableViewDelegate, NSTextFieldDelegate, NSTextViewDelegate>
@end

@implementation AIPresetManager {
    AIPresetStore* _store;
    AIPresetPanel* _window;
    NSTextField* _hint;
    NSTextField* _emptyLabel;
    NSView* _form;
    NSArray<AIPreset*>* _shown;
    BOOL _loadingForm;                  //the fields are being filled in: that is not an edit
}

-(instancetype)initWithStore:(AIPresetStore*)store {
    self = [super init];
    if (self) {
        _store = store;
        _window = [[AIPresetPanel alloc] initWithContentRect:NSMakeRect(0, 0, 580, 420)
                                                   styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskNonactivatingPanel
                                                     backing:NSBackingStoreBuffered defer:YES];
        _window.releasedWhenClosed = NO;
        _window.title = @"Kiểu chuyển đổi của bạn";
        __weak AIPresetManager* weakSelf = self;
        _window.onCancel = ^{ [weakSelf close:nil]; };
        [self buildContent];
        [self reloadSelecting:nil];
    }
    return self;
}

-(NSPanel*)window { return _window; }

-(void)beginForWindow:(NSWindow*)parent completion:(void (^)(void))completion {
    AIPresetStore* store = _store;
    [parent beginSheet:_window completionHandler:^(NSModalResponse code) {
        [store flush];
        if (completion != nil)
            completion();
    }];
    [_window makeFirstResponder:_shown.count > 0 ? _table : _addButton];
}

-(void)close:(id)sender {
    [_window.sheetParent endSheet:_window];
}

#pragma mark - Building the sheet

-(NSTextField*)captionWithText:(NSString*)text {
    NSTextField* caption = [NSTextField labelWithString:text];
    caption.font = [NSFont systemFontOfSize:11 weight:NSFontWeightMedium];
    caption.textColor = [NSColor secondaryLabelColor];
    return caption;
}

-(NSButton*)listButtonWithSymbol:(NSString*)symbol label:(NSString*)label action:(SEL)action {
    NSButton* button = [NSButton buttonWithImage:VOKSymbol(symbol, 12, NSFontWeightRegular) target:self action:action];
    button.bezelStyle = NSBezelStyleRounded;
    button.toolTip = label;
    [button setAccessibilityLabel:label];
    return button;
}

-(void)buildContent {
    NSView* content = _window.contentView;
    NSTextField* heading = VOKLabel(@"Kiểu chuyển đổi của bạn", 13, NSFontWeightSemibold, nil);
    NSTextField* intro = VOKLabel(@"Thẻ “Yêu thích” hiện các kiểu dưới đây, đúng thứ tự này. Muốn ghim một kiểu có sẵn, bấm chuột phải vào nút của nó trong cửa sổ Trợ lý AI.",
                                  11, NSFontWeightRegular, [NSColor secondaryLabelColor]);

    NSScrollView* listScroll = [[NSScrollView alloc] init];
    listScroll.hasVerticalScroller = YES;
    listScroll.autohidesScrollers = YES;
    listScroll.borderType = NSBezelBorder;
    _table = [[NSTableView alloc] init];
    NSTableColumn* column = [[NSTableColumn alloc] initWithIdentifier:@"preset"];
    column.resizingMask = NSTableColumnAutoresizingMask;
    [_table addTableColumn:column];
    _table.headerView = nil;
    _table.rowHeight = 26;
    _table.dataSource = self;
    _table.delegate = self;
    [_table setAccessibilityLabel:@"Các kiểu trong thẻ Yêu thích"];
    listScroll.documentView = _table;

    _addButton = [self listButtonWithSymbol:@"plus" label:@"Tạo kiểu mới" action:@selector(add:)];
    _removeButton = [self listButtonWithSymbol:@"minus" label:@"Xóa kiểu này" action:@selector(remove:)];
    _upButton = [self listButtonWithSymbol:@"arrow.up" label:@"Đưa lên trước" action:@selector(moveUp:)];
    _downButton = [self listButtonWithSymbol:@"arrow.down" label:@"Đưa xuống sau" action:@selector(moveDown:)];

    _titleField = [NSTextField textFieldWithString:@""];
    _titleField.placeholderString = @"Ví dụ: Dịch sang tiếng Nhật";
    _titleField.delegate = self;
    _summaryField = [NSTextField textFieldWithString:@""];
    _summaryField.placeholderString = @"Hiện khi rê chuột vào nút (không bắt buộc)";
    _summaryField.delegate = self;

    NSScrollView* instructionScroll = [NSTextView scrollableTextView];
    instructionScroll.hasVerticalScroller = YES;
    instructionScroll.autohidesScrollers = YES;
    instructionScroll.borderType = NSBezelBorder;
    _instructionView = instructionScroll.documentView;
    _instructionView.delegate = self;
    _instructionView.textContainerInset = NSMakeSize(4, 6);
    _instructionView.font = [NSFont systemFontOfSize:13];
    _instructionView.richText = NO;
    _instructionView.allowsUndo = YES;
    //sent to the AI as it is: nothing may be "corrected"
    _instructionView.automaticQuoteSubstitutionEnabled = NO;
    _instructionView.automaticDashSubstitutionEnabled = NO;
    _instructionView.automaticTextReplacementEnabled = NO;
    _instructionView.automaticSpellingCorrectionEnabled = NO;
    [_instructionView setAccessibilityLabel:@"Câu lệnh cho AI"];
    [_titleField setAccessibilityLabel:@"Tiêu đề"];
    [_summaryField setAccessibilityLabel:@"Mô tả ngắn"];

    _pinCheckbox = [NSButton checkboxWithTitle:@"Ghim vào Yêu thích" target:self action:@selector(pinChanged:)];
    _hint = VOKLabel(@"", 11, NSFontWeightRegular, [NSColor secondaryLabelColor]);

    NSTextField* titleCaption = [self captionWithText:@"Tiêu đề"];
    NSTextField* summaryCaption = [self captionWithText:@"Mô tả ngắn"];
    NSTextField* instructionCaption = [self captionWithText:@"Câu lệnh cho AI"];
    _form = [[NSView alloc] init];
    for (NSView* view in @[titleCaption, _titleField, summaryCaption, _summaryField, instructionCaption, instructionScroll, _hint, _pinCheckbox]) {
        view.translatesAutoresizingMaskIntoConstraints = NO;
        [_form addSubview:view];
    }
    _emptyLabel = VOKLabel(@"Chưa có kiểu nào.\nBấm + để tạo kiểu của riêng bạn.", 13, NSFontWeightRegular, [NSColor secondaryLabelColor]);
    _emptyLabel.alignment = NSTextAlignmentCenter;

    NSButton* done = [NSButton buttonWithTitle:@"Xong" target:self action:@selector(close:)];
    done.keyEquivalent = @"\r";
    done.keyEquivalentModifierMask = NSEventModifierFlagCommand;     //↩ alone is for the fields: a title is typed before the instruction
    done.toolTip = @"Đóng (⌘↩)";

    NSArray<NSButton*>* listButtons = @[_addButton, _removeButton, _upButton, _downButton];
    for (NSView* view in [@[heading, intro, listScroll, _form, _emptyLabel, done] arrayByAddingObjectsFromArray:listButtons]) {
        view.translatesAutoresizingMaskIntoConstraints = NO;
        [content addSubview:view];
    }
    [NSLayoutConstraint activateConstraints:@[
        [heading.topAnchor constraintEqualToAnchor:content.topAnchor constant:kMargin],
        [heading.leadingAnchor constraintEqualToAnchor:content.leadingAnchor constant:kMargin],
        [intro.topAnchor constraintEqualToAnchor:heading.bottomAnchor constant:4],
        [intro.leadingAnchor constraintEqualToAnchor:heading.leadingAnchor],
        [intro.trailingAnchor constraintEqualToAnchor:content.trailingAnchor constant:-kMargin],

        [listScroll.topAnchor constraintEqualToAnchor:intro.bottomAnchor constant:14],
        [listScroll.leadingAnchor constraintEqualToAnchor:heading.leadingAnchor],
        [listScroll.widthAnchor constraintEqualToConstant:kListWidth],
        [listScroll.bottomAnchor constraintEqualToAnchor:_addButton.topAnchor constant:-10],
        [_addButton.leadingAnchor constraintEqualToAnchor:heading.leadingAnchor],
        [_addButton.bottomAnchor constraintEqualToAnchor:content.bottomAnchor constant:-kMargin],

        [_form.topAnchor constraintEqualToAnchor:listScroll.topAnchor],
        [_form.leadingAnchor constraintEqualToAnchor:listScroll.trailingAnchor constant:kMargin],
        [_form.trailingAnchor constraintEqualToAnchor:content.trailingAnchor constant:-kMargin],
        [_form.bottomAnchor constraintEqualToAnchor:done.topAnchor constant:-12],
        [done.trailingAnchor constraintEqualToAnchor:content.trailingAnchor constant:-kMargin],
        [done.bottomAnchor constraintEqualToAnchor:content.bottomAnchor constant:-kMargin],

        [titleCaption.topAnchor constraintEqualToAnchor:_form.topAnchor],
        [titleCaption.leadingAnchor constraintEqualToAnchor:_form.leadingAnchor],
        [_titleField.topAnchor constraintEqualToAnchor:titleCaption.bottomAnchor constant:4],
        [_titleField.leadingAnchor constraintEqualToAnchor:_form.leadingAnchor],
        [_titleField.trailingAnchor constraintEqualToAnchor:_form.trailingAnchor],
        [summaryCaption.topAnchor constraintEqualToAnchor:_titleField.bottomAnchor constant:10],
        [summaryCaption.leadingAnchor constraintEqualToAnchor:_form.leadingAnchor],
        [_summaryField.topAnchor constraintEqualToAnchor:summaryCaption.bottomAnchor constant:4],
        [_summaryField.leadingAnchor constraintEqualToAnchor:_form.leadingAnchor],
        [_summaryField.trailingAnchor constraintEqualToAnchor:_form.trailingAnchor],
        [instructionCaption.topAnchor constraintEqualToAnchor:_summaryField.bottomAnchor constant:10],
        [instructionCaption.leadingAnchor constraintEqualToAnchor:_form.leadingAnchor],
        [instructionScroll.topAnchor constraintEqualToAnchor:instructionCaption.bottomAnchor constant:4],
        [instructionScroll.leadingAnchor constraintEqualToAnchor:_form.leadingAnchor],
        [instructionScroll.trailingAnchor constraintEqualToAnchor:_form.trailingAnchor],
        [_hint.topAnchor constraintEqualToAnchor:instructionScroll.bottomAnchor constant:6],
        [_hint.leadingAnchor constraintEqualToAnchor:_form.leadingAnchor],
        [_hint.trailingAnchor constraintEqualToAnchor:_form.trailingAnchor],
        [_pinCheckbox.topAnchor constraintEqualToAnchor:_hint.bottomAnchor constant:8],
        [_pinCheckbox.leadingAnchor constraintEqualToAnchor:_form.leadingAnchor],
        [_pinCheckbox.bottomAnchor constraintEqualToAnchor:_form.bottomAnchor],

        [_emptyLabel.centerXAnchor constraintEqualToAnchor:_form.centerXAnchor],
        [_emptyLabel.centerYAnchor constraintEqualToAnchor:_form.centerYAnchor],
        [_emptyLabel.widthAnchor constraintLessThanOrEqualToAnchor:_form.widthAnchor],
    ]];
    for (NSUInteger i = 0; i < listButtons.count; i++) {
        [listButtons[i].widthAnchor constraintEqualToConstant:36].active = YES;
        if (i > 0) {
            [listButtons[i].leadingAnchor constraintEqualToAnchor:listButtons[i - 1].trailingAnchor constant:6].active = YES;
            [listButtons[i].centerYAnchor constraintEqualToAnchor:listButtons[0].centerYAnchor].active = YES;
        }
    }
}

#pragma mark - The list and the form

-(AIPreset*)selectedPreset {
    NSInteger row = _table.selectedRow;
    return row >= 0 && row < (NSInteger)_shown.count ? _shown[(NSUInteger)row] : nil;
}

//The list again, with the row of `identifier` selected; when it is not there any more, the row that took its place
-(void)reloadSelecting:(NSString*)identifier {
    NSInteger row = MAX(0, _table.selectedRow);
    _shown = _store.entries;
    [_table reloadData];
    for (NSUInteger i = 0; i < _shown.count; i++)
        if ([_shown[i].identifier isEqualToString:identifier])
            row = (NSInteger)i;
    row = MIN(row, (NSInteger)_shown.count - 1);
    if (row >= 0) {
        [_table selectRowIndexes:[NSIndexSet indexSetWithIndex:(NSUInteger)row] byExtendingSelection:NO];
        [_table scrollRowToVisible:row];
    }
    [self loadForm];
}

-(void)loadForm {
    AIPreset* preset = [self selectedPreset];
    _loadingForm = YES;
    _titleField.stringValue = preset.title ?: @"";
    _summaryField.stringValue = preset.summary ?: @"";
    [_instructionView.undoManager removeAllActions];         //undo must not go back into another conversion
    _instructionView.string = preset.instruction ?: @"";
    _loadingForm = NO;

    BOOL custom = preset != nil && [_store isCustom:preset.identifier];
    _titleField.enabled = custom;
    _summaryField.enabled = custom;
    _instructionView.editable = custom;
    _instructionView.textColor = custom ? [NSColor labelColor] : [NSColor secondaryLabelColor];
    _form.hidden = preset == nil;
    _emptyLabel.hidden = preset != nil;
    [self updateControls];
}

-(void)updateControls {
    AIPreset* preset = [self selectedPreset];
    BOOL custom = preset != nil && [_store isCustom:preset.identifier];
    BOOL pinned = preset != nil && [_store isPinned:preset.identifier];
    NSUInteger pinnedCount = 0;
    for (AIPreset* one in _shown)
        pinnedCount += [_store isPinned:one.identifier] ? 1 : 0;
    _addButton.enabled = _store.canAddMore;
    _removeButton.enabled = custom;
    _upButton.enabled = pinned && _table.selectedRow > 0;
    _downButton.enabled = pinned && _table.selectedRow + 1 < (NSInteger)pinnedCount;     //the pinned ones come first
    _pinCheckbox.state = pinned ? NSControlStateValueOn : NSControlStateValueOff;
    _pinCheckbox.enabled = pinned || _store.canPinMore;
    _pinCheckbox.title = _pinCheckbox.enabled ? @"Ghim vào Yêu thích" : @"Ghim vào Yêu thích (đã đủ 10 kiểu)";
    if (!custom)
        _hint.stringValue = @"Kiểu có sẵn: ghim, bỏ ghim và sắp xếp được, không sửa được nội dung.";
    else if ([_store presetWithIdentifier:preset.identifier] == nil)
        _hint.stringValue = @"Cần có tiêu đề và câu lệnh thì nút mới hiện ra. Ví dụ câu lệnh: “Dịch sang tiếng Nhật, giọng lịch sự.”";
    else
        _hint.stringValue = @"Đoạn văn trong ô yêu cầu được tự gắn vào sau câu lệnh này.";
}

#pragma mark Editing

//Writes what is in the fields into the conversion
-(void)fieldsDidChange {
    AIPreset* preset = [self selectedPreset];
    if (preset == nil || _loadingForm)
        return;
    NSInteger row = _table.selectedRow;
    if (![_store updatePreset:preset.identifier title:_titleField.stringValue summary:_summaryField.stringValue instruction:_instructionView.string])
        return;
    _shown = _store.entries;
    [_table reloadDataForRowIndexes:[NSIndexSet indexSetWithIndex:(NSUInteger)row] columnIndexes:[NSIndexSet indexSetWithIndex:0]];
    [self updateControls];
}

-(void)controlTextDidChange:(NSNotification*)notification { [self fieldsDidChange]; }
-(void)textDidChange:(NSNotification*)notification { [self fieldsDidChange]; }

//Tab goes to the next control like in a form, it is not a character of the instruction
-(BOOL)textView:(NSTextView*)textView doCommandBySelector:(SEL)command {
    if (command == @selector(insertTab:)) {
        [_window selectNextKeyView:nil];
        return YES;
    }
    if (command == @selector(insertBacktab:)) {
        [_window selectPreviousKeyView:nil];
        return YES;
    }
    return NO;
}

#pragma mark Buttons

-(void)add:(id)sender {
    NSString* identifier = [_store addPresetWithTitle:@"Kiểu mới" summary:@"" instruction:@""];
    if (identifier == nil)
        return;
    [self reloadSelecting:identifier];
    [_window makeFirstResponder:_titleField];
    [_titleField selectText:nil];
}

-(void)remove:(id)sender {
    AIPreset* preset = [self selectedPreset];
    if (preset == nil)
        return;
    NSAlert* alert = [[NSAlert alloc] init];
    alert.messageText = [NSString stringWithFormat:@"Xóa kiểu “%@”?", preset.title.length > 0 ? preset.title : @"chưa đặt tên"];
    alert.informativeText = @"Không thể hoàn tác việc này.";
    //the safe choice is the default one, the destructive one is in red
    [alert addButtonWithTitle:@"Hủy"];
    [alert addButtonWithTitle:@"Xóa"].hasDestructiveAction = YES;
    [alert beginSheetModalForWindow:_window completionHandler:^(NSModalResponse code) {
        if (code == NSAlertSecondButtonReturn)
            [self removeSelectedPreset];
    }];
}

-(void)removeSelectedPreset {
    if ([_store removePreset:[self selectedPreset].identifier])
        [self reloadSelecting:nil];
}

-(void)moveUp:(id)sender { [self moveBy:-1]; }
-(void)moveDown:(id)sender { [self moveBy:1]; }

-(void)moveBy:(NSInteger)delta {
    NSString* identifier = [self selectedPreset].identifier;
    if ([_store movePinned:identifier by:delta])
        [self reloadSelecting:identifier];
}

-(void)pinChanged:(id)sender {
    NSString* identifier = [self selectedPreset].identifier;
    if (_pinCheckbox.state == NSControlStateValueOn)
        [_store pin:identifier];
    else
        [_store unpin:identifier];
    [self reloadSelecting:identifier];
}

#pragma mark Table

-(NSInteger)numberOfRowsInTableView:(NSTableView*)tableView {
    return (NSInteger)_shown.count;
}

-(NSView*)tableView:(NSTableView*)tableView viewForTableColumn:(NSTableColumn*)column row:(NSInteger)row {
    NSTableCellView* cell = [tableView makeViewWithIdentifier:@"cell" owner:self];
    if (cell == nil) {
        cell = [[NSTableCellView alloc] init];
        cell.identifier = @"cell";
        NSTextField* title = [NSTextField labelWithString:@""];
        title.lineBreakMode = NSLineBreakByTruncatingTail;
        NSImageView* pin = [[NSImageView alloc] init];
        pin.contentTintColor = [NSColor secondaryLabelColor];
        cell.textField = title;
        cell.imageView = pin;
        for (NSView* view in @[title, pin]) {
            view.translatesAutoresizingMaskIntoConstraints = NO;
            [cell addSubview:view];
        }
        [NSLayoutConstraint activateConstraints:@[
            [title.leadingAnchor constraintEqualToAnchor:cell.leadingAnchor constant:4],
            [title.trailingAnchor constraintLessThanOrEqualToAnchor:pin.leadingAnchor constant:-6],
            [title.centerYAnchor constraintEqualToAnchor:cell.centerYAnchor],
            [pin.trailingAnchor constraintEqualToAnchor:cell.trailingAnchor constant:-4],
            [pin.centerYAnchor constraintEqualToAnchor:cell.centerYAnchor],
            [pin.widthAnchor constraintEqualToConstant:14],
        ]];
    }
    AIPreset* preset = _shown[(NSUInteger)row];
    cell.textField.stringValue = preset.title.length > 0 ? preset.title : @"(Chưa đặt tên)";
    BOOL pinned = [_store isPinned:preset.identifier];
    cell.imageView.image = pinned ? VOKSymbol(@"pin.fill", 10, NSFontWeightRegular) : nil;
    [cell.imageView setAccessibilityLabel:pinned ? @"Đã ghim" : nil];
    return cell;
}

-(void)tableViewSelectionDidChange:(NSNotification*)notification {
    [self loadForm];
}

@end

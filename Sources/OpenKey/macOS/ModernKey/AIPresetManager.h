//
//  AIPresetManager.h
//  VOpenKey
//
//  The sheet of the AI window where the user writes conversions of their own and orders the pinned ones. The list has what the tab "Yêu thích"
//  shows, in its order; ready-made conversions are in it when they are pinned (they are pinned with the right button of the mouse in the AI
//  window) and cannot be edited. Changes are saved as they are made.
//

#import <Cocoa/Cocoa.h>
#import "AIPresetStore.h"

@interface AIPresetManager : NSObject

-(instancetype)initWithStore:(AIPresetStore*)store;

/// Shows the sheet on `parent`; `completion` is called when it was closed.
-(void)beginForWindow:(NSWindow*)parent completion:(void (^)(void))completion;

#pragma mark For tests

@property (nonatomic, readonly) NSPanel* window;
@property (nonatomic, readonly) NSTableView* table;
@property (nonatomic, readonly) NSTextField* titleField;
@property (nonatomic, readonly) NSTextField* summaryField;
@property (nonatomic, readonly) NSTextView* instructionView;
@property (nonatomic, readonly) NSButton* pinCheckbox;
@property (nonatomic, readonly) NSButton* addButton;
@property (nonatomic, readonly) NSButton* removeButton;
@property (nonatomic, readonly) NSButton* upButton;
@property (nonatomic, readonly) NSButton* downButton;
/// What "−" does once the user said yes.
-(void)removeSelectedPreset;

@end

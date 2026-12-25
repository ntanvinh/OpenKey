//
//  AIPresetStore.h
//  VOpenKey
//
//  The conversions the user pinned in the tab "Yêu thích" of the AI window, and the ones the user wrote. They are kept in
//  ~/Library/Application Support/VOpenKey/ai-presets-user.json; the rules (limits, order, what is dropped from a file that is wrong) are in
//  engine/AIUserPresets.h, which the Windows program uses too. The ready-made conversions (AIPresets) are not in the file.
//

#import <Foundation/Foundation.h>
#import "AIPresets.h"

@interface AIPresetStore : NSObject

+(AIPresetStore*)shared;
/// For tests: a file of their own. A file that cannot be read is kept next to it under another name and the lists start empty.
-(instancetype)initWithFileURL:(NSURL*)file;

/// What the tab "Yêu thích" has, in order: the pinned ones, then the user's own that are not pinned. Without those that have no title or no
/// instruction yet.
@property (nonatomic, readonly) NSArray<AIPreset*>* favorites;
/// The same with those too: what the window that manages them lists.
@property (nonatomic, readonly) NSArray<AIPreset*>* entries;

/// Ready-made or the user's own; nil when there is none, or when it is not finished.
-(AIPreset*)presetWithIdentifier:(NSString*)identifier;
-(BOOL)isCustom:(NSString*)identifier;
-(BOOL)isPinned:(NSString*)identifier;
@property (nonatomic, readonly) BOOL canPinMore;
@property (nonatomic, readonly) BOOL canAddMore;

/// Each says whether something changed, and saves the file at once.
-(BOOL)pin:(NSString*)identifier;
-(BOOL)unpin:(NSString*)identifier;
-(BOOL)movePinned:(NSString*)identifier by:(NSInteger)delta;
/// The identifier of the new one, nil when there are too many.
-(NSString*)addPresetWithTitle:(NSString*)title summary:(NSString*)summary instruction:(NSString*)instruction;
-(BOOL)removePreset:(NSString*)identifier;

/// For every key that is typed: the file is written a moment later, or by -flush.
-(BOOL)updatePreset:(NSString*)identifier title:(NSString*)title summary:(NSString*)summary instruction:(NSString*)instruction;
-(void)flush;

@end

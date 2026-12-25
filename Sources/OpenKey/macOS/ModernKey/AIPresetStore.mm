//
//  AIPresetStore.mm
//  VOpenKey
//

#import "AIPresetStore.h"
#import "AppInfo.h"
#include "AIUserPresets.h"

static const NSTimeInterval kSaveDelay = 0.4;   //changes made in quick succession (typing) are saved once

static std::string Utf8(NSString* text) {
    return std::string(text.UTF8String ?: "");
}

static NSString* Text(const std::string& utf8) {
    return [NSString stringWithUTF8String:utf8.c_str()] ?: @"";
}

@implementation AIPresetStore {
    NSURL* _file;
    vpreset::UserPresets _presets;
    BOOL _needsSave;
    BOOL _saveScheduled;
}

+(AIPresetStore*)shared {
    static AIPresetStore* shared;
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        NSURL* support = [[NSFileManager defaultManager] URLsForDirectory:NSApplicationSupportDirectory inDomains:NSUserDomainMask].firstObject;
        shared = [[AIPresetStore alloc] initWithFileURL:[[support URLByAppendingPathComponent:VOK_DATA_DIR_NAME isDirectory:YES]
                                                         URLByAppendingPathComponent:@"ai-presets-user.json"]];
    });
    return shared;
}

-(instancetype)initWithFileURL:(NSURL*)file {
    self = [super init];
    if (self) {
        _file = file;
        std::vector<std::string> system;
        for (AIPreset* preset in [AIPresets all])
            system.push_back(Utf8(preset.identifier));
        NSData* data = [NSData dataWithContentsOfURL:file];
        std::string text((const char*)data.bytes, data.length);
        if (!_presets.load(text, system) && data != nil) {
            //not something this app wrote and not readable: keep it where the user can find it, then start over
            NSString* name = [NSString stringWithFormat:@"ai-presets-user-unreadable-%.0f.json", [NSDate date].timeIntervalSince1970];
            [[NSFileManager defaultManager] moveItemAtURL:file toURL:[[file URLByDeletingLastPathComponent] URLByAppendingPathComponent:name] error:nil];
            NSLog(@"%@: the file of the AI conversions could not be read, kept as %@", VOK_APP_NAME, name);
        }
    }
    return self;
}

#pragma mark Reading

-(NSArray<AIPreset*>*)presetsOnlyUsable:(BOOL)onlyUsable {
    NSMutableArray<AIPreset*>* result = [NSMutableArray array];
    for (const std::string& identifier : _presets.favorites()) {
        const vpreset::UserPreset* own = _presets.find(identifier);
        if (own != NULL && onlyUsable && !own->usable())
            continue;
        [result addObject:own != NULL ? [self presetFromOwn:*own] : [AIPresets presetWithIdentifier:Text(identifier)]];
    }
    return result;
}

-(AIPreset*)presetFromOwn:(const vpreset::UserPreset&)own {
    return [AIPreset userPresetWithIdentifier:Text(own.id) title:Text(own.title) summary:Text(own.summary) instruction:Text(own.instruction)];
}

-(NSArray<AIPreset*>*)favorites { return [self presetsOnlyUsable:YES]; }
-(NSArray<AIPreset*>*)entries { return [self presetsOnlyUsable:NO]; }

-(AIPreset*)presetWithIdentifier:(NSString*)identifier {
    const vpreset::UserPreset* own = _presets.find(Utf8(identifier));
    if (own != NULL)
        return own->usable() ? [self presetFromOwn:*own] : nil;
    return [AIPresets presetWithIdentifier:identifier];
}

-(BOOL)isCustom:(NSString*)identifier { return _presets.find(Utf8(identifier)) != NULL; }
-(BOOL)isPinned:(NSString*)identifier { return _presets.isPinned(Utf8(identifier)); }
-(BOOL)canPinMore { return _presets.canPinMore(); }
-(BOOL)canAddMore { return _presets.canAddMore(); }

#pragma mark Changing

-(BOOL)saveIf:(BOOL)changed {
    if (changed) {
        _needsSave = YES;
        [self flush];
    }
    return changed;
}

-(BOOL)pin:(NSString*)identifier { return [self saveIf:_presets.pin(Utf8(identifier))]; }
-(BOOL)unpin:(NSString*)identifier { return [self saveIf:_presets.unpin(Utf8(identifier))]; }
-(BOOL)movePinned:(NSString*)identifier by:(NSInteger)delta { return [self saveIf:_presets.movePinned(Utf8(identifier), (int)delta)]; }
-(BOOL)removePreset:(NSString*)identifier { return [self saveIf:_presets.remove(Utf8(identifier))]; }

static vpreset::UserPreset MakePreset(NSString* identifier, NSString* title, NSString* summary, NSString* instruction) {
    vpreset::UserPreset preset;
    preset.id = Utf8(identifier);
    preset.title = Utf8(title);
    preset.summary = Utf8(summary);
    preset.instruction = Utf8(instruction);
    return preset;
}

-(NSString*)addPresetWithTitle:(NSString*)title summary:(NSString*)summary instruction:(NSString*)instruction {
    NSString* identifier = [@"user." stringByAppendingString:[NSUUID UUID].UUIDString];
    return [self saveIf:_presets.add(MakePreset(identifier, title, summary, instruction))] ? identifier : nil;
}

-(BOOL)updatePreset:(NSString*)identifier title:(NSString*)title summary:(NSString*)summary instruction:(NSString*)instruction {
    if (!_presets.update(MakePreset(identifier, title, summary, instruction)))
        return NO;
    _needsSave = YES;
    if (!_saveScheduled) {
        _saveScheduled = YES;
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(kSaveDelay * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{
            self->_saveScheduled = NO;
            [self flush];
        });
    }
    return YES;
}

-(void)flush {
    if (!_needsSave)
        return;
    const std::string text = _presets.serialize();
    NSFileManager* fm = [NSFileManager defaultManager];
    [fm createDirectoryAtURL:[_file URLByDeletingLastPathComponent] withIntermediateDirectories:YES attributes:@{NSFilePosixPermissions: @0700} error:nil];
    NSError* error = nil;
    if ([[NSData dataWithBytes:text.data() length:text.size()] writeToURL:_file options:NSDataWritingAtomic error:&error]) {
        //an instruction can hold private text (a name, a signature): only for this user
        [fm setAttributes:@{NSFilePosixPermissions: @0600} ofItemAtPath:_file.path error:nil];
        _needsSave = NO;
    } else {
        NSLog(@"%@: could not save the AI conversions: %@", VOK_APP_NAME, error);
    }
}

@end

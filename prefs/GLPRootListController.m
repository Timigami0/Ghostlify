#import <UIKit/UIKit.h>
#import <Preferences/PSSpecifier.h>
#import "GLPRootListController.h"
#import "GLUIModeStore.h"
#include "GLStoreFile.h"
#include "GLSharedUI.h"

static NSString * const GLSharedStoredKey = @"sharedStored";
static NSString * const GLSharedDeviceKey = @"sharedDevice";
static NSString * const GLSharedVersionKey = @"sharedVersion";

@implementation GLPRootListController {
    /* The unsaved shared profile; only Save stores it. Decisions are in src/GLSharedUI.h. */
    NSString *_draftMachine;
    NSString *_draftVersion;
}

- (NSArray *)specifiers {
    if (!_draftMachine) {
        char machine[GL_MACHINE_LEN], version[GL_ROOT_OSVERSION_LEN];
        gl_shared_draft(GLStorePlistPath().fileSystemRepresentation, machine, version);
        _draftMachine = @(machine);
        _draftVersion = @(version);
    }
    if (!_specifiers) _specifiers = [self loadSpecifiersFromPlistName:@"Root" target:self];
    return _specifiers;
}

/* valuesDataSource and titlesDataSource of the Device list (Root.plist). */
- (NSArray *)deviceValues {
    NSMutableArray *values = [NSMutableArray array];
    for (int i = 0; i < gl_device_count; i++) [values addObject:@(gl_devices[i].machine)];
    return values;
}

- (NSArray *)deviceTitles {
    NSMutableArray *titles = [NSMutableArray array];
    for (int i = 0; i < gl_device_count; i++) [titles addObject:@(gl_devices[i].marketing)];
    return titles;
}

- (id)readPreferenceValue:(PSSpecifier *)specifier {
    NSString *key = [specifier propertyForKey:@"key"];
    if ([GLSharedDeviceKey isEqual:key]) return _draftMachine;
    if ([GLSharedVersionKey isEqual:key]) return _draftVersion;
    if ([GLSharedStoredKey isEqual:key]) {
        char text[GL_SHARED_TEXT_LEN];
        gl_shared_stored_text(GLStorePlistPath().fileSystemRepresentation, text, sizeof text);
        return @(text);
    }
    if (![GLUIModeKey isEqual:key]) return [super readPreferenceValue:specifier];
    NSString *mode = nil;
    GLUIModeRead(GLStorePlistPath(), &mode); /* any failure shows Local; a write attempt reports it */
    return mode;
}

- (void)setPreferenceValue:(id)value specifier:(PSSpecifier *)specifier {
    NSString *key = [specifier propertyForKey:@"key"];
    if ([GLSharedDeviceKey isEqual:key]) {
        _draftMachine = [value isKindOfClass:NSString.class] ? [value copy] : @"";
        return;
    }
    if ([GLSharedVersionKey isEqual:key]) {
        _draftVersion = [value isKindOfClass:NSString.class] ? [value copy] : @"";
        return;
    }
    if (![GLUIModeKey isEqual:key]) {
        [super setPreferenceValue:value specifier:specifier];
        return;
    }
    if (GLUIModeWrite(GLStorePlistPath(), value) == GL_UIMODE_OK) return;

    [self reloadSpecifier:specifier]; /* show the stored value, not the attempted one */
    [self presentNotice:@"Not saved" message:@"The Ghostlify settings file could not be read or written."];
}

- (void)saveSharedProfile {
    [self.view endEditing:YES]; /* commits the text being typed into the draft */

    const char *path = GLStorePlistPath().fileSystemRepresentation;
    GLSharedResult r = gl_shared_save(path,
        _draftMachine.UTF8String, [_draftMachine lengthOfBytesUsingEncoding:NSUTF8StringEncoding],
        _draftVersion.UTF8String, [_draftVersion lengthOfBytesUsingEncoding:NSUTF8StringEncoding]);
    char text[GL_SHARED_TEXT_LEN];
    if (r == GL_SHARED_OK) {
        [self reloadSpecifierID:GLSharedStoredKey];
        gl_shared_saved_text(path, text, sizeof text);
        [self presentNotice:@"Shared profile saved" message:@(text)];
        return;
    }
    gl_shared_reason_text(r, _draftMachine.UTF8String, text, sizeof text);
    [self presentNotice:@"Not saved" message:@(text)];
}

- (void)removeSharedProfile {
    GLSharedResult r = gl_shared_remove(GLStorePlistPath().fileSystemRepresentation);
    [self reloadSpecifierID:GLSharedStoredKey];
    if (r == GL_SHARED_OK) return;
    char text[GL_SHARED_TEXT_LEN];
    gl_shared_reason_text(r, NULL, text, sizeof text);
    [self presentNotice:@"Not removed" message:@(text)];
}

- (void)presentNotice:(NSString *)title message:(NSString *)message {
    UIAlertController *alert = [UIAlertController alertControllerWithTitle:title
                                                                   message:message
                                                            preferredStyle:UIAlertControllerStyleAlert];
    [alert addAction:[UIAlertAction actionWithTitle:@"OK" style:UIAlertActionStyleCancel handler:nil]];
    [self presentViewController:alert animated:YES completion:nil];
}

@end

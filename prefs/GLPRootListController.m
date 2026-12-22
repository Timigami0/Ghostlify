#import <UIKit/UIKit.h>
#import <Preferences/PSSpecifier.h>
#import "GLPRootListController.h"
#import "GLUIModeStore.h"
#include "GLStoreFile.h"

@implementation GLPRootListController

- (NSArray *)specifiers {
    if (!_specifiers) _specifiers = [self loadSpecifiersFromPlistName:@"Root" target:self];
    return _specifiers;
}

- (id)readPreferenceValue:(PSSpecifier *)specifier {
    if (![GLUIModeKey isEqual:[specifier propertyForKey:@"key"]]) return [super readPreferenceValue:specifier];
    NSString *mode = nil;
    GLUIModeRead(GLStorePlistPath(), &mode); /* any failure shows Local; a write attempt reports it */
    return mode;
}

- (void)setPreferenceValue:(id)value specifier:(PSSpecifier *)specifier {
    if (![GLUIModeKey isEqual:[specifier propertyForKey:@"key"]]) {
        [super setPreferenceValue:value specifier:specifier];
        return;
    }
    if (GLUIModeWrite(GLStorePlistPath(), value) == GL_UIMODE_OK) return;

    [self reloadSpecifier:specifier]; /* show the stored value, not the attempted one */
    UIAlertController *alert =
        [UIAlertController alertControllerWithTitle:@"Not saved"
                                            message:@"The Ghostlify settings file could not be read or written."
                                     preferredStyle:UIAlertControllerStyleAlert];
    [alert addAction:[UIAlertAction actionWithTitle:@"OK" style:UIAlertActionStyleCancel handler:nil]];
    [self presentViewController:alert animated:YES completion:nil];
}

@end

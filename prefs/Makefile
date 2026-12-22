include $(THEOS)/makefiles/common.mk

BUNDLE_NAME = GhostlifyPrefs

GhostlifyPrefs_FILES = GLPRootListController.m GLUIModeStore.m ../src/GLStoreFile.m ../src/GLStore.c ../src/GLSafeRead.c ../src/GLProfile.c
GhostlifyPrefs_FRAMEWORKS = UIKit
GhostlifyPrefs_PRIVATE_FRAMEWORKS = Preferences
GhostlifyPrefs_INSTALL_PATH = /Library/PreferenceBundles
GhostlifyPrefs_CFLAGS = -fobjc-arc -I../src -Wall -Werror

include $(THEOS_MAKE_PATH)/bundle.mk

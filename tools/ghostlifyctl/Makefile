include $(THEOS)/makefiles/common.mk

TOOL_NAME = ghostlifyctl

ghostlifyctl_FILES = main.m ../../src/GLProfile.c ../../src/GLStore.c ../../src/GLSafeRead.c ../../src/GLStoreFile.m
ghostlifyctl_LIBRARIES = crane
ghostlifyctl_CFLAGS = -fobjc-arc -I../../src -Wall -Werror
ghostlifyctl_INSTALL_PATH = /usr/bin

include $(THEOS_MAKE_PATH)/tool.mk

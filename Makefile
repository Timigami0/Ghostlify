export THEOS_PACKAGE_SCHEME = rootless
export ARCHS = arm64 arm64e
export TARGET = iphone:clang:latest:15.0

include $(THEOS)/makefiles/common.mk

TWEAK_NAME = Ghostlify

Ghostlify_FILES = Tweak.xm src/GLProfile.c src/GLProvider.c src/GLRouter.c src/GLProcess.c src/GLCraneProvider.m
Ghostlify_LIBRARIES = crane sandy
Ghostlify_CFLAGS = -fobjc-arc -Isrc -Wall -Werror

include $(THEOS_MAKE_PATH)/tweak.mk

LOCAL_PATH := $(call my-dir)

include $(CLEAR_VARS)
LOCAL_MODULE := main

SDL_PATH := ../SDL
GAME_ROOT := $(LOCAL_PATH)/../../../..
ENGINE_ROOT := $(if $(wildcard $(GAME_ROOT)/../monokernel-iso/core/monokernel.c),$(GAME_ROOT)/../monokernel-iso,$(GAME_ROOT)/../iso-engine)

LOCAL_C_INCLUDES := \
	$(LOCAL_PATH) \
	$(LOCAL_PATH)/$(SDL_PATH)/include \
	$(GAME_ROOT)/src \
	$(ENGINE_ROOT)/core \
	$(ENGINE_ROOT)/render

LOCAL_SRC_FILES := \
	game.c \
	roster.c \
	audio.c \
	hud_gl.c \
	main.c \
	egl_compat.c \
	monokernel.c \
	renderer_gles3.c

LOCAL_CFLAGS := -std=c99 -O3 -ffast-math -Wall -Wextra -Werror -Wpedantic
LOCAL_LDFLAGS := -Wl,-z,max-page-size=16384
LOCAL_SHARED_LIBRARIES := SDL2
LOCAL_LDLIBS := -lGLESv3 -lGLESv2 -lEGL -lOpenSLES -llog -landroid -lm

include $(BUILD_SHARED_LIBRARY)

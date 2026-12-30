# AmiWave Mobile: the app (app/), the code shared with the Amiga version (shared/)
# and libmad, copied in next to this file by the CI (aw/)
LOCAL_PATH := $(call my-dir)

include $(CLEAR_VARS)
LOCAL_MODULE := main
LOCAL_C_INCLUDES := $(LOCAL_PATH)/../SDL/include $(LOCAL_PATH)/aw/app $(LOCAL_PATH)/aw/shared $(LOCAL_PATH)/aw/libmad
LOCAL_CFLAGS := -O2 -Wno-pointer-sign -DHAVE_CONFIG_H -DFPM_64BIT -DOPT_ACCURACY
LOCAL_SRC_FILES := \
    aw/app/amain.c aw/app/dplayer.c aw/app/dsource.c aw/app/dradio.c aw/app/dpodcast.c aw/app/dart.c aw/app/daac.c \
    aw/app/dtext.c aw/app/dfiles.c aw/app/dandroid.c \
    aw/shared/hqrender.c aw/shared/rgbgfx.c aw/shared/viz.c aw/shared/vis.c aw/shared/skin.c \
    aw/shared/skinwin.c aw/shared/inflate.c aw/shared/fontdata.c aw/shared/mp3info.c \
    aw/libmad/bit.c aw/libmad/fixed.c aw/libmad/frame.c aw/libmad/huffman.c \
    aw/libmad/layer12.c aw/libmad/layer3.c aw/libmad/stream.c aw/libmad/synth.c \
    aw/libmad/timer.c aw/libmad/version.c
LOCAL_SHARED_LIBRARIES := SDL2
LOCAL_STATIC_LIBRARIES := curl mbedtls mbedx509 mbedcrypto
LOCAL_LDLIBS := -lGLESv1_CM -lGLESv2 -lOpenSLES -llog -landroid -lz
include $(BUILD_SHARED_LIBRARY)

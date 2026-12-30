# AmiWave Mobile - a preview build for Linux (SDL2, libcurl): the phone
# layout in a window, for trying changes without a phone.
#   make            ./amiwave-preview [file.mp3]
# Real builds: Android and iOS, by .github/workflows/build.yml
CC      ?= cc
B       = build
CFLAGS  = -O2 -Wall -Wno-pointer-sign -Wno-unused-function -Iapp -Ishared -Ilibmad -DAW_FAKE_MOBILE \
          $(shell sdl2-config --cflags) $(shell curl-config --cflags 2>/dev/null)
MADFLAGS = -O2 -w -DHAVE_CONFIG_H -DFPM_64BIT -DOPT_ACCURACY -Ilibmad
LIBS    = $(shell sdl2-config --libs) $(shell curl-config --libs 2>/dev/null || echo -lcurl) -lm
EXE     = amiwave-preview

APP    = amain.c dplayer.c dsource.c dradio.c dpodcast.c dart.c daac.c dtext.c dfiles.c
SHARED = hqrender.c rgbgfx.c viz.c vis.c skin.c skinwin.c inflate.c fontdata.c mp3info.c
MAD    = bit.c fixed.c frame.c huffman.c layer12.c layer3.c stream.c synth.c timer.c version.c
OBJ    = $(APP:%.c=$(B)/%.o) $(SHARED:%.c=$(B)/s_%.o) $(MAD:%.c=$(B)/mad_%.o)

$(EXE): $(OBJ)
	$(CC) -o $@ $(OBJ) $(LIBS)
$(B)/%.o: app/%.c app/aw.h | $(B)
	$(CC) $(CFLAGS) -c -o $@ $<
$(B)/s_%.o: shared/%.c | $(B)
	$(CC) $(CFLAGS) -c -o $@ $<
$(B)/mad_%.o: libmad/%.c | $(B)
	$(CC) $(MADFLAGS) -c -o $@ $<
$(B):
	mkdir -p $(B)
clean:
	rm -rf $(B) $(EXE)
.PHONY: clean

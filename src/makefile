#
# Linux makefile
#

SDL_CFLAGS+=$(shell if command -v sdl-config >/dev/null 2>&1; then sdl-config --cflags; elif command -v sdl2-config >/dev/null 2>&1; then sdl2-config --cflags; elif command -v pkg-config >/dev/null 2>&1 && pkg-config --exists sdl2; then pkg-config --cflags sdl2; fi)
SDL_LIBS+=$(shell if command -v sdl-config >/dev/null 2>&1; then sdl-config --libs; elif command -v sdl2-config >/dev/null 2>&1; then sdl2-config --libs; elif command -v pkg-config >/dev/null 2>&1 && pkg-config --exists sdl2; then pkg-config --libs sdl2; fi)
CFLAGS+=$(SDL_CFLAGS)
PREFIX=../linux/
SUFFIX=
LIBS+=$(SDL_LIBS)
UNAME_S:=$(shell uname -s)
ifeq ($(UNAME_S),Darwin)
LIBS+=-framework CoreMIDI -framework CoreFoundation
endif

include makefile.common

install: $(PREFIX)goattrk2 $(PREFIX)gt2reloc $(PREFIX)ins2snd2 $(PREFIX)mod2sng $(PREFIX)sngspli2 $(PREFIX)goattracker-cli
	install $? /usr/local/bin
	install $(PREFIX)goattracker.1 /usr/local/man/man1

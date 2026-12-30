ZIG ?= zig
APP := 星海小站.app
CONTENTS := $(APP)/Contents
FLAGS := -Ibuild -O2 -Wall -Wextra
CORE := src/umi.c src/weather.c
ENGINE := $(CORE) src/umi.h src/weather.h build/panorama.h
WIN := src/win.c src/perf_win.c src/rtss.c

.PHONY: all mac test
all: UmiClock.exe mac

build/panorama.h: art/prepare.py art/blue-hour.png
	python3 art/prepare.py

build/umi.res: src/umi.rc src/umi.manifest build/panorama.h
	$(ZIG) rc /fo build/umi.res src/umi.rc

UmiClock.exe: $(ENGINE) $(WIN) src/perf_win.h src/rtss.h build/umi.res
	$(ZIG) cc -target x86_64-windows-gnu -std=c11 $(FLAGS) -s $(CORE) $(WIN) build/umi.res \
	  -o $@ -Wl,--subsystem,windows -luser32 -lgdi32 -ladvapi32 -lwinhttp -lpdh

mac: $(ENGINE) src/mac.m src/Info.plist
	mkdir -p "$(CONTENTS)/MacOS" "$(CONTENTS)/Resources"
	cp src/Info.plist "$(CONTENTS)"
	cp build/umi.icns "$(CONTENTS)/Resources"
	clang -arch arm64 -arch x86_64 -mmacosx-version-min=12 $(FLAGS) -fobjc-arc \
	  $(CORE) src/mac.m -framework Cocoa -o "$(CONTENTS)/MacOS/UmiClock"
	codesign --force --sign - "$(APP)"

test: $(ENGINE) src/preview.c src/rtss.c src/rtss.h
	clang -g -O1 -fsanitize=address,undefined -Ibuild $(CORE) src/rtss.c src/preview.c -o build/test
	build/test

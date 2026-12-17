CXX := /Library/Developer/CommandLineTools/usr/bin/clang++
SDK := /Library/Developer/CommandLineTools/SDKs/MacOSX.sdk
CXXFLAGS := -std=c++17 -O2 -Wall -Wextra -DGL_SILENCE_DEPRECATION -isysroot $(SDK) $(shell sdl2-config --cflags)
LDFLAGS := -isysroot $(SDK) $(shell sdl2-config --libs) -framework OpenGL -framework AudioToolbox -framework CoreFoundation -Wl,-rpath,/opt/homebrew/lib

SRCS := src/main.cpp src/assets.cpp src/audio.cpp src/input.cpp src/renderer.cpp src/save.cpp src/game_map.cpp src/game_entities.cpp src/game_screens.cpp
OBJS := $(SRCS:src/%.cpp=build/%.o)
TARGET := build/Hopmon
APP := Hopmon.app

.PHONY: all app clean

all: $(APP)

build/%.o: src/%.cpp
	@mkdir -p build
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(TARGET): $(OBJS)
	$(CXX) $(OBJS) $(LDFLAGS) -o $@

$(APP): $(TARGET) Info.plist
	@rm -rf $(APP)
	@mkdir -p $(APP)/Contents/MacOS $(APP)/Contents/Resources
	@cp $(TARGET) $(APP)/Contents/MacOS/Hopmon
	@cp Info.plist $(APP)/Contents/Info.plist
	@printf "APPL????" > $(APP)/Contents/PkgInfo
	@cp -R assets $(APP)/Contents/Resources/assets
	@if [ -f Hopmon.icns ]; then cp Hopmon.icns $(APP)/Contents/Resources/Hopmon.icns; fi
	@codesign --force --deep --sign - $(APP) 2>/dev/null || true

clean:
	rm -rf build $(APP)

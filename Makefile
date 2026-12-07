BUILD_DIR := build

ifeq ($(OS),Windows_NT)
TARGET := bin/Debug/main.exe
else
UNAME_S := $(shell uname -s 2>/dev/null)
ifeq ($(UNAME_S),Darwin)
TARGET := bin/macOS/main
else
TARGET := bin/Linux/main
endif
endif

SOURCES := $(wildcard src/*.c src/*.cpp)
HEADERS := $(wildcard include/*.h include/*.hpp)

.PHONY: all clean run

all: $(TARGET)

$(TARGET): CMakeLists.txt CMakePresets.json $(SOURCES) $(HEADERS)
	cmake -S . -B $(BUILD_DIR) -DCMAKE_BUILD_TYPE=Debug
	cmake --build $(BUILD_DIR)

clean:
	cmake -E rm -rf $(BUILD_DIR) bin/Linux bin/macOS bin/Debug bin/Release bin/RelWithDebInfo

run: $(TARGET)
	cmake --build $(BUILD_DIR) --target run

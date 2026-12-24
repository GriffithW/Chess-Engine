EXE ?= engine

ifeq ($(OS),Windows_NT)
    EXT := .exe
else
    EXT :=
    UNAME := $(shell uname -s)
endif

BUILD_DIR := build-make

ifeq ($(UNAME),Darwin)
# Mac: build directly. nnue.cpp embeds the net by a path relative to this folder.
ifeq ($(origin CXX),default)
    CXX := clang++
endif
all:
	$(CXX) -std=c++20 -O3 -DNDEBUG -mcpu=native -flto -Isrc/fathom src/*.cpp -o $(EXE)
else
all:
	cmake -S . -B $(BUILD_DIR) -DCMAKE_BUILD_TYPE=Release
	cmake --build $(BUILD_DIR) --config Release
	cmake -E copy $(BUILD_DIR)/engine$(EXT) $(EXE)$(EXT)
endif

clean:
	cmake -E rm -rf $(BUILD_DIR)

.PHONY: all clean
EXE ?= engine

ifeq ($(OS),Windows_NT)
    EXT := .exe
else
    EXT :=
endif

BUILD_DIR := build-make

all:
	cmake -S . -B $(BUILD_DIR) -DCMAKE_BUILD_TYPE=Release
	cmake --build $(BUILD_DIR) --config Release
	cmake -E copy $(BUILD_DIR)/engine$(EXT) $(EXE)$(EXT)

clean:
	cmake -E rm -rf $(BUILD_DIR)

.PHONY: all clean
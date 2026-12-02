# Thin wrapper around CMake. `make` builds (if needed) and runs the app.
BUILD_DIR ?= build
BUILD_TYPE ?= Release
GENERATOR := $(shell command -v ninja >/dev/null 2>&1 && echo "-G Ninja")

.PHONY: run build configure test clean

run: build
	./$(BUILD_DIR)/improv-toolkit

build: $(BUILD_DIR)/CMakeCache.txt
	cmake --build $(BUILD_DIR) --target improv-toolkit

$(BUILD_DIR)/CMakeCache.txt:
	cmake -S . -B $(BUILD_DIR) $(GENERATOR) -DCMAKE_BUILD_TYPE=$(BUILD_TYPE)

configure:
	cmake -S . -B $(BUILD_DIR) $(GENERATOR) -DCMAKE_BUILD_TYPE=$(BUILD_TYPE)

test: $(BUILD_DIR)/CMakeCache.txt
	cmake --build $(BUILD_DIR)
	ctest --test-dir $(BUILD_DIR) --output-on-failure

clean:
	rm -rf $(BUILD_DIR)

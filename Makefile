.DEFAULT_GOAL := all

CC = gcc
PYTHON ?= python3
CFLAGS ?= -O2
BUILD_DIR ?= build
SIMULATOR ?= simulador

PROJECT_CPPFLAGS := -Iinclude -D_POSIX_C_SOURCE=200809L
PROJECT_CFLAGS := -std=c17 -Wall -Wextra -Wpedantic

SOURCES := $(wildcard src/*.c)
OBJECTS := $(SOURCES:src/%.c=$(BUILD_DIR)/%.o)
DISK_OBJECT := $(BUILD_DIR)/disk.o
TEST_OBJECT := $(BUILD_DIR)/test_disk.o
TEST_BINARY := $(BUILD_DIR)/test_disk
DEMOS := demo-contigua demo-enlazada demo-indexada demo-fragmentacion

.PHONY: all clean test sanitizers $(DEMOS)

all: $(SIMULATOR)

$(SIMULATOR): $(OBJECTS)
	mkdir -p $(@D)
	$(CC) $(LDFLAGS) $^ $(LDLIBS) -o $@

$(BUILD_DIR)/%.o: src/%.c
	mkdir -p $(@D)
	$(CC) $(PROJECT_CPPFLAGS) $(CPPFLAGS) $(PROJECT_CFLAGS) $(CFLAGS) -MMD -MP -c $< -o $@

$(TEST_OBJECT): tests/test_disk.c
	mkdir -p $(@D)
	$(CC) $(PROJECT_CPPFLAGS) $(CPPFLAGS) $(PROJECT_CFLAGS) $(CFLAGS) -MMD -MP -c $< -o $@

$(TEST_BINARY): $(TEST_OBJECT) $(DISK_OBJECT)
	$(CC) $(LDFLAGS) $^ $(LDLIBS) -o $@

test: $(SIMULATOR) $(TEST_BINARY)
	$(abspath $(TEST_BINARY))
	$(PYTHON) tests/test_simulation.py $(abspath $(SIMULATOR))

sanitizers:
	ASAN_OPTIONS=detect_leaks=1:halt_on_error=1 UBSAN_OPTIONS=halt_on_error=1 $(MAKE) \
		BUILD_DIR=build/sanitizers SIMULATOR=build/sanitizers/simulador \
		CFLAGS="-O1 -g -fno-omit-frame-pointer -fno-pie -fsanitize=address,undefined" \
		LDFLAGS="-no-pie -fsanitize=address,undefined" test

$(DEMOS): demo-%: $(SIMULATOR)
	$(SHELL) scripts/demo.sh $* $(abspath $(SIMULATOR))

clean:
	rm -rf build simulador

-include $(OBJECTS:.o=.d) $(TEST_OBJECT:.o=.d)

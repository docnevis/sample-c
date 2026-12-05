CC ?= cc
CFLAGS ?= -std=c11 -Wall -Wextra -Wpedantic -O2
CPPFLAGS += -Iinclude -D_POSIX_C_SOURCE=200809L

BUILD_DIR := build
TARGET := kvstore
TEST_TARGET := $(BUILD_DIR)/test_kvstore

LIB_SOURCES := src/kvstore.c src/persist.c src/command.c
LIB_OBJECTS := $(LIB_SOURCES:src/%.c=$(BUILD_DIR)/%.o)

.PHONY: all test check clean

all: $(TARGET)

$(TARGET): $(LIB_OBJECTS) $(BUILD_DIR)/main.o
	$(CC) $(CFLAGS) -o $@ $^

$(TEST_TARGET): $(LIB_OBJECTS) $(BUILD_DIR)/test_kvstore.o
	$(CC) $(CFLAGS) -o $@ $^

$(BUILD_DIR)/%.o: src/%.c | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) -MMD -MP -c -o $@ $<

$(BUILD_DIR)/%.o: test/%.c | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) -MMD -MP -c -o $@ $<

$(BUILD_DIR):
	mkdir -p $@

test: $(TEST_TARGET)
	./$(TEST_TARGET) $(BUILD_DIR) && echo "all tests passed"

check: all test

clean:
	rm -rf $(BUILD_DIR) $(TARGET) *.tmp

-include $(wildcard $(BUILD_DIR)/*.d)

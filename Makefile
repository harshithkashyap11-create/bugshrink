CC ?= gcc
SANITIZER_CC ?= $(shell command -v clang >/dev/null 2>&1 && printf '%s' clang || printf '%s' "$(CC)")
MODE ?= release
PREFIX ?= $(HOME)/.local
BINDIR ?= $(PREFIX)/bin
BUILD := build/$(MODE)
BIN ?= bin

CPPFLAGS += -D_POSIX_C_SOURCE=200809L -D_XOPEN_SOURCE=700 -D_DEFAULT_SOURCE -Iinclude -Isrc
WARNINGS := -std=c17 -Wall -Wextra -Wpedantic -Wconversion -Wshadow -Wstrict-prototypes -Wformat=2
OPT_release := -O2 -g
OPT_debug := -O0 -g3
OPT_sanitize := -O1 -g3 -fno-omit-frame-pointer -fno-pie -fsanitize=address,undefined -fno-sanitize-recover=all
LINK_sanitize := -no-pie -fsanitize=address,undefined
CFLAGS += $(WARNINGS) $(OPT_$(MODE))
LDFLAGS += $(LINK_$(MODE))

SOURCES := $(sort $(shell find src -name '*.c') $(wildcard benchmarks/*.c))
OBJECTS := $(patsubst %.c,$(BUILD)/%.o,$(SOURCES))
CLI_OBJECTS := $(filter-out $(BUILD)/src/main.o,$(OBJECTS))
TEST_SOURCES := $(filter-out tests/process_fixture.c,$(sort $(shell find tests -name '*.c')))
TEST_OBJECTS := $(patsubst %.c,$(BUILD)/%.o,$(TEST_SOURCES))
EXAMPLE_SOURCES := $(wildcard examples/*/target.c)
EXAMPLES := $(patsubst examples/%/target.c,bin/examples/%,$(EXAMPLE_SOURCES)) bin/examples/06_oracle
DEMONSTRATIONS := greedy ddmin exhaustive backtracking branch-bound hierarchical adaptive comparison
DEMO_TARGETS := $(addprefix demo-,$(DEMONSTRATIONS))

.PHONY: all debug release test sanitize valgrind benchmark demo demo-all run $(DEMO_TARGETS) examples install uninstall clean
all: $(BIN)/bugshrink

debug:
	$(MAKE) MODE=debug BIN=build/debug/bin all

release: all

$(BUILD)/%.o: %.c
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(CFLAGS) -MMD -MP -c $< -o $@

$(BIN)/bugshrink: $(OBJECTS)
	@mkdir -p $(@D)
	$(CC) $(OBJECTS) $(LDFLAGS) $(LDLIBS) -o $@

$(BIN)/test-suite: $(CLI_OBJECTS) $(TEST_OBJECTS)
	@mkdir -p $(@D)
	$(CC) $(CLI_OBJECTS) $(TEST_OBJECTS) $(LDFLAGS) $(LDLIBS) -o $@

bin/examples/%: examples/%/target.c
	@mkdir -p $(@D)
	$(CC) $(WARNINGS) -O2 $< -o $@

bin/examples/06_oracle: examples/06_custom_oracle/oracle.c
	@mkdir -p $(@D)
	$(CC) $(WARNINGS) -O2 $< -o $@

bin/process-fixture: tests/process_fixture.c
	@mkdir -p $(@D)
	$(CC) $(WARNINGS) -O2 $< -o $@

examples: $(EXAMPLES)

test: all examples bin/process-fixture $(BIN)/test-suite
	./$(BIN)/test-suite
	./tests/test_integration.sh ./$(BIN)/bugshrink bin/examples

sanitize:
	ASAN_OPTIONS=detect_leaks=1 UBSAN_OPTIONS=halt_on_error=1 $(MAKE) CC="$(SANITIZER_CC)" MODE=sanitize BUILD=build/sanitize/$(notdir $(SANITIZER_CC)) BIN=build/sanitize/$(notdir $(SANITIZER_CC))/bin test

valgrind: all examples bin/process-fixture $(BIN)/test-suite
	@if command -v valgrind >/dev/null 2>&1; then \
	  valgrind --child-silent-after-fork=yes --leak-check=full --show-leak-kinds=all --errors-for-leak-kinds=all --track-fds=yes --error-exitcode=99 ./$(BIN)/test-suite; \
	else printf '%s\n' 'Valgrind unavailable (optional)'; fi

benchmark: all
	@mkdir -p benchmarks/results
	./$(BIN)/bugshrink benchmark --report benchmarks/results/benchmark.csv --force

demo run: all examples
	@./$(BIN)/bugshrink

demo-all: all examples
	./demo/run_demo.sh

$(DEMO_TARGETS): all examples
	./demo/run_demo.sh $(@:demo-%=%)

install: all
	install -d "$(DESTDIR)$(BINDIR)"
	install -m 755 "$(BIN)/bugshrink" "$(DESTDIR)$(BINDIR)/bugshrink"

uninstall:
	rm -f "$(DESTDIR)$(BINDIR)/bugshrink"

clean:
	rm -rf build bin output benchmarks/results

-include $(OBJECTS:.o=.d) $(TEST_OBJECTS:.o=.d)

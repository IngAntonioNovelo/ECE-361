# Keep normal and sanitizer artifacts separate so compiler options never mix.
CC = gcc
CPPFLAGS = -I.
CFLAGS = -std=c11 -Wall -Wextra -Werror -g
LDLIBS = -lm
BUILD_DIR = .build

# Link HW1's original field helpers without modifying that homework.
APP_SOURCES = main.c sensor.c fsm.c store.c aux.c report.c clock.c status.c iom361_r4.c
APP_OBJECTS = $(APP_SOURCES:%.c=$(BUILD_DIR)/%.o) $(BUILD_DIR)/hw01_bits.o

# Register every C test explicitly so new coverage is visible in the build rules.
TEST_NAMES = test_fsm_table test_fsm_events test_fsm_actions test_sensor \
             test_record_compare test_store test_aux test_report test_clock test_status \
             test_scenarios
TEST_BINS = $(addprefix $(BUILD_DIR)/tests/,$(TEST_NAMES))
TEST_OBJECTS = $(addsuffix .o,$(TEST_BINS))

.PHONY: all test sanitize clean
all: thermostat

thermostat: $(BUILD_DIR)/thermostat
	cp $< $@

# Keep instrumented application binaries isolated, just like test executables.
$(BUILD_DIR)/thermostat: $(APP_OBJECTS)
	$(CC) $(LDFLAGS) $^ -o $@ $(LDLIBS)

# Compile HW1 helpers into this project's artifact directory only.
$(BUILD_DIR)/hw01_bits.o: ../hw01/bits.c ../hw01/bits.h
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(CFLAGS) -MMD -MP -c $< -o $@

# Track included headers automatically and create directories as needed.
$(BUILD_DIR)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(CFLAGS) -MMD -MP -c $< -o $@

$(addprefix $(BUILD_DIR)/tests/,test_fsm_table test_fsm_events test_fsm_actions): $(BUILD_DIR)/tests/%: $(BUILD_DIR)/tests/%.o $(BUILD_DIR)/fsm.o
	$(CC) $(LDFLAGS) $^ -o $@ $(LDLIBS)

$(BUILD_DIR)/tests/test_sensor: $(BUILD_DIR)/tests/test_sensor.o $(BUILD_DIR)/sensor.o $(BUILD_DIR)/iom361_r4.o
	$(CC) $(LDFLAGS) $^ -o $@ $(LDLIBS)

# Store tests use record data types but need no sensor or hardware functions.
$(addprefix $(BUILD_DIR)/tests/,test_record_compare test_store): $(BUILD_DIR)/tests/%: $(BUILD_DIR)/tests/%.o $(BUILD_DIR)/store.o
	$(CC) $(LDFLAGS) $^ -o $@ $(LDLIBS)

# Statistics tests exercise the private chains through the public interface.
$(BUILD_DIR)/tests/test_aux: $(BUILD_DIR)/tests/test_aux.o $(BUILD_DIR)/aux.o
	$(CC) $(LDFLAGS) $^ -o $@ $(LDLIBS)

# Report tests use the public record-store interface and a temporary output file.
$(BUILD_DIR)/tests/test_report: $(BUILD_DIR)/tests/test_report.o $(BUILD_DIR)/report.o $(BUILD_DIR)/store.o $(BUILD_DIR)/clock.o
	$(CC) $(LDFLAGS) $^ -o $@ $(LDLIBS)

# Exercise the same clock and status helpers used by the application.
$(BUILD_DIR)/tests/test_clock: $(BUILD_DIR)/tests/test_clock.o $(BUILD_DIR)/clock.o
	$(CC) $(LDFLAGS) $^ -o $@ $(LDLIBS)

$(BUILD_DIR)/tests/test_status: $(BUILD_DIR)/tests/test_status.o $(BUILD_DIR)/status.o $(BUILD_DIR)/hw01_bits.o
	$(CC) $(LDFLAGS) $^ -o $@ $(LDLIBS)

# Cross-module replay checks state reentry and statistics for the same fixture.
$(BUILD_DIR)/tests/test_scenarios: $(BUILD_DIR)/tests/test_scenarios.o $(BUILD_DIR)/fsm.o $(BUILD_DIR)/aux.o $(BUILD_DIR)/status.o $(BUILD_DIR)/hw01_bits.o
	$(CC) $(LDFLAGS) $^ -o $@ $(LDLIBS)

# Run every implemented test even if one fails; totals count test programs.
# Count the two shell suites separately from individual C test programs.
test: $(TEST_BINS) $(BUILD_DIR)/thermostat
	@passed=0; failed=0; \
	for test_bin in $(TEST_BINS); do \
		if "$$test_bin"; then passed=$$((passed + 1)); \
		else failed=$$((failed + 1)); fi; \
	done; \
	if sh tests/test_replay.sh $(BUILD_DIR)/thermostat; then passed=$$((passed + 1)); \
	else failed=$$((failed + 1)); fi; \
	if sh tests/test_scenario_outputs.sh $(BUILD_DIR)/thermostat; then passed=$$((passed + 1)); \
	else failed=$$((failed + 1)); fi; \
	printf 'Summary: %d test programs passed, %d failed\n' "$$passed" "$$failed"; \
	test "$$failed" -eq 0

# Instrument both compilation and linking, preserving ordinary test artifacts.
sanitize:
	$(MAKE) BUILD_DIR=.build-sanitize \
		CFLAGS='$(CFLAGS) -fsanitize=address,undefined -fno-omit-frame-pointer' \
		LDFLAGS='$(LDFLAGS) -fsanitize=address,undefined' test

# Remove only artifacts owned by this Makefile.
clean:
	rm -rf .build .build-sanitize
	rm -f thermostat

-include $(APP_OBJECTS:.o=.d) $(TEST_OBJECTS:.o=.d)

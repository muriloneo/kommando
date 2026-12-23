# Kommando - pure-C host tests
#
# These tests build with the system gcc and run on the dev machine: no
# ESP-IDF toolchain, no QEMU, no emulator.
#
# Usage:
#   make -C firmware/host_test           # logic tests, a second or two
#   make -C firmware/host_test ui        # UI tests on real LVGL, no display.
#                                        # The first run compiles LVGL: use -j8
#   make -C firmware/host_test check     # both
#   make -C firmware/host_test clean
#
# Add a new logic test by listing it in TESTS, declaring SRC_<name>, and
# creating a matching test_<name>.c in this directory.

CC      := gcc
CSTD    := -std=c11
WARN    := -Wall -Wextra -Wpedantic -Werror -Wno-unused-parameter
OPT     := -O0 -g
SAN     := -fsanitize=address,undefined -fno-sanitize-recover=all
INC     := -I../main -I.
CFLAGS  := $(CSTD) $(WARN) $(OPT) $(SAN) $(INC)

BUILD   := build

TESTS   := commands_parse commands_dedupe screen_timeout

SRC_commands_parse  := ../main/commands_parse.c
SRC_commands_dedupe := ../main/commands_dedupe.c ../main/commands_parse.c
SRC_screen_timeout  := ../main/screen_timeout.c

HEADERS := $(wildcard ../main/*.h ../main/ui/*.h)

all: $(addprefix $(BUILD)/test_, $(TESTS))
	@echo "==> Running host tests"
	@fail=0; for t in $^; do \
	  echo "-- $$t"; \
	  $$t || fail=1; \
	done; \
	if [ $$fail -ne 0 ]; then \
	  echo "HOST TESTS FAILED"; exit 1; \
	else \
	  echo "ALL HOST TESTS PASSED"; \
	fi

$(BUILD):
	@mkdir -p $(BUILD)

.SECONDEXPANSION:
$(addprefix $(BUILD)/test_, $(TESTS)): $(BUILD)/test_%: test_%.c $$(SRC_$$*) $(HEADERS) | $(BUILD)
	$(CC) $(CFLAGS) $(filter %.c,$^) -o $@

# ---- UI tests: the real main/ui module on real LVGL ------------------------

LVGL_DIR  := ../managed_components/lvgl__lvgl
LVGL_SRC  := $(shell find $(LVGL_DIR)/src -name '*.c')
LVGL_OBJ  := $(patsubst $(LVGL_DIR)/src/%.c,$(BUILD)/lvgl/%.o,$(LVGL_SRC))
UI_CONF   := ui_lv_conf/lv_conf.h
UI_INC    := -Iui_lv_conf -I$(LVGL_DIR) -I../main/ui
UI_SRC    := test_ui_panel.c ../main/ui/ui_panel.c ../main/ui/ui_state.c ../main/ui/ui_theme.c \
             $(wildcard ../main/ui/fonts/*.c)

ui: $(BUILD)/test_ui_panel
	$<

$(BUILD)/lvgl/%.o: $(LVGL_DIR)/src/%.c $(UI_CONF)
	@mkdir -p $(@D)
	@$(CC) $(CSTD) -O1 -w -DLV_CONF_INCLUDE_SIMPLE $(UI_INC) -c $< -o $@

$(BUILD)/liblvgl.a: $(LVGL_OBJ)
	@rm -f $@
	@ar rcs $@ $^

$(BUILD)/test_ui_panel: $(UI_SRC) $(BUILD)/liblvgl.a $(HEADERS) $(UI_CONF)
	$(CC) $(CSTD) -Wall -Wextra -Werror $(OPT) $(SAN) -DLV_CONF_INCLUDE_SIMPLE $(UI_INC) \
	  $(UI_SRC) $(BUILD)/liblvgl.a -lm -o $@

check: all ui

clean:
	rm -rf $(BUILD)

.PHONY: all ui check clean

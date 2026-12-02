CC = clang
CFLAGS ?= -O2 -Wall -Wextra
BUILD ?= build
MODULES ?= $(BUILD)/modules
PKG_CONFIG ?= pkg-config
MODULE_SOURCES = $(wildcard $(MODULES)/*.c)

ifeq ($(shell uname -s),Darwin)
ARCH_FLAGS = -arch arm64
SUFFIX = dylib
SHARED_FLAGS = -dynamiclib -Wl,-install_name,@rpath/$(@F)
else
SUFFIX = so
SHARED_FLAGS = -shared
DL_LIBS = -ldl
endif

.PHONY: all gui modules
all: $(BUILD)/bbcp-run
gui: $(BUILD)/bbcp-gtk2
modules: $(patsubst %.c,%.$(SUFFIX),$(MODULE_SOURCES))
	@test -n "$(MODULE_SOURCES)" || { printf 'No generated C modules in %s\n' "$(MODULES)" >&2; exit 1; }

$(BUILD):
	mkdir -p "$@"

$(BUILD)/bbcp-run: loader.c main.c loader.h module.h | $(BUILD)
	$(CC) $(ARCH_FLAGS) $(CPPFLAGS) $(CFLAGS) -std=c11 loader.c main.c $(LDFLAGS) $(DL_LIBS) -o "$@"

$(BUILD)/bbcp-gtk2: loader.c gtk2.c loader.h module.h | $(BUILD)
	$(PKG_CONFIG) --print-errors --exists gtk+-2.0
	$(CC) $(ARCH_FLAGS) $(CPPFLAGS) $(CFLAGS) -std=c11 \
	    $$($(PKG_CONFIG) --cflags gtk+-2.0) loader.c gtk2.c \
	    $(LDFLAGS) $(DL_LIBS) $$($(PKG_CONFIG) --libs gtk+-2.0) -o "$@"

%.$(SUFFIX): %.c module.h
	$(CC) $(ARCH_FLAGS) $(CPPFLAGS) $(CFLAGS) -std=c11 -I. -fPIC -fvisibility=hidden \
	    $(SHARED_FLAGS) "$<" $(LDFLAGS) -o "$@"

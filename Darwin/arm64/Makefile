CC = clang
CFLAGS ?= -O2 -Wall -Wextra
BUILD ?= build
MODULES ?= $(BUILD)/modules
PKG_CONFIG ?= pkg-config
MODULE_SOURCES = $(wildcard $(MODULES)/*.c)
LIBRARIES = $(patsubst %.c,%.$(SUFFIX),$(MODULE_SOURCES))
LOADER = loader.c ocf.c
LOADER_HEADERS = loader.h module.h ocf.h

ifeq ($(shell uname -s),Darwin)
ARCH_FLAGS = -arch arm64
SUFFIX = dylib
SHARED_FLAGS = -dynamiclib -Wl,-install_name,@rpath/$(@F)
else
SUFFIX = so
SHARED_FLAGS = -shared
DL_LIBS = -ldl
endif

.PHONY: all gui modules ocf
all: $(BUILD)/bbcp-run $(BUILD)/bbcp-pack-ocf
gui: $(BUILD)/bbcp-gtk2
modules: $(LIBRARIES)
	@test -n "$(MODULE_SOURCES)" || { printf 'No generated C modules in %s\n' "$(MODULES)" >&2; exit 1; }

ocf: modules $(BUILD)/bbcp-pack-ocf
	@set -e; for image in $(LIBRARIES); do \
	    name=$${image##*/}; \
	    "$(BUILD)/bbcp-pack-ocf" "$(MODULES)" "$${name%.*}" "$$image"; \
	done

$(BUILD):
	mkdir -p "$@"

$(BUILD)/bbcp-run: $(LOADER) main.c $(LOADER_HEADERS) | $(BUILD)
	$(CC) $(ARCH_FLAGS) $(CPPFLAGS) $(CFLAGS) -std=c11 $(LOADER) main.c $(LDFLAGS) $(DL_LIBS) -o "$@"

$(BUILD)/bbcp-pack-ocf: ocf.c ocf.h pack.c | $(BUILD)
	$(CC) $(ARCH_FLAGS) $(CPPFLAGS) $(CFLAGS) -std=c11 ocf.c pack.c $(LDFLAGS) -o "$@"

$(BUILD)/bbcp-gtk2: $(LOADER) gtk2.c editor.c editor.h odc.c odc.h $(LOADER_HEADERS) | $(BUILD)
	$(PKG_CONFIG) --print-errors --exists gtk+-2.0 gio-2.0
	$(CC) $(ARCH_FLAGS) $(CPPFLAGS) $(CFLAGS) -std=c11 \
	    $$($(PKG_CONFIG) --cflags gtk+-2.0 gio-2.0) $(LOADER) gtk2.c editor.c odc.c \
	    $(LDFLAGS) $(DL_LIBS) $$($(PKG_CONFIG) --libs gtk+-2.0 gio-2.0) -o "$@"

%.$(SUFFIX): %.c module.h
	$(CC) $(ARCH_FLAGS) $(CPPFLAGS) $(CFLAGS) -std=c11 -I. -fPIC -fvisibility=hidden \
	    $(SHARED_FLAGS) "$<" $(LDFLAGS) $(LDLIBS) -o "$@"

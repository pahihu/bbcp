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
FFI_CFLAGS ?= $(shell $(PKG_CONFIG) --cflags libffi)
endif

FFI_LIBS ?= -lffi

.PHONY: all gui modules ocf kernel-native kernel-shared
all: $(BUILD)/bbcp-run $(BUILD)/bbcp-pack-ocf
gui: $(BUILD)/bbcp-gtk2
kernel-native: $(BUILD)/bbcp-kernel.o $(BUILD)/bbcp-foreign.o $(BUILD)/bbcp-platform.o $(BUILD)/bbcp-bootstrap.o
kernel-shared: $(BUILD)/libbbcp-kernel.$(SUFFIX)
modules: $(LIBRARIES)
	@test -n "$(MODULE_SOURCES)" || { printf 'No generated C modules in %s\n' "$(MODULES)" >&2; exit 1; }

ocf: modules $(BUILD)/bbcp-pack-ocf
	@set -e; for image in $(LIBRARIES); do \
	    name=$${image##*/}; \
	    "$(BUILD)/bbcp-pack-ocf" "$(MODULES)" "$${name%.*}" "$$image"; \
	done

$(BUILD):
	mkdir -p "$@"

$(BUILD)/bbcp-kernel.o: kernel.c kernel.h | $(BUILD)
	$(CC) $(ARCH_FLAGS) $(CPPFLAGS) $(CFLAGS) $(FFI_CFLAGS) -std=c11 -fPIC -fvisibility=hidden -c kernel.c -o "$@"

$(BUILD)/bbcp-foreign.o: foreign.c kernel.h | $(BUILD)
	$(CC) $(ARCH_FLAGS) $(CPPFLAGS) $(CFLAGS) -std=c11 -fPIC -c foreign.c -o "$@"

$(BUILD)/bbcp-platform.o: platform.c kernel.h | $(BUILD)
	$(CC) $(ARCH_FLAGS) $(CPPFLAGS) $(CFLAGS) -std=c11 -fPIC -c platform.c -o "$@"

$(BUILD)/bbcp-bootstrap.o: bootstrap.c kernel.h | $(BUILD)
	$(CC) $(ARCH_FLAGS) $(CPPFLAGS) $(CFLAGS) -std=c11 -fPIC -c bootstrap.c -o "$@"

$(BUILD)/libbbcp-kernel.$(SUFFIX): kernel.c foreign.c platform.c bootstrap.c kernel.h | $(BUILD)
	$(CC) $(ARCH_FLAGS) $(CPPFLAGS) $(CFLAGS) $(FFI_CFLAGS) -std=c11 -fPIC -fno-omit-frame-pointer \
	    $(SHARED_FLAGS) kernel.c foreign.c platform.c bootstrap.c $(LDFLAGS) $(FFI_LIBS) $(DL_LIBS) -lm -pthread -o "$@"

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

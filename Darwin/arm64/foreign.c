/* Darwin native foreign import service. Libraries are pinned for process
 * lifetime because the original Kernel permits procedure values to escape
 * the importing module. The single-threaded CP loader owns this registry. */
#include "kernel.h"
#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct Library {
    struct Library *next;
    void *handle;
    char name[256];
} Library;
static Library *libraries;

/* CP CHAR is a 16-bit code unit. For now accept only bounded ASCII names;
 * reject unsupported names rather than silently substituting characters. */
static int name8(char out[256], long long address, int count)
{
    if (!address || count <= 0) return 0;
    const uint16_t *name = (const uint16_t *)(uintptr_t)address;
    for (int i = 0; i < count && i < 256; ++i) {
        uint16_t c = name[i];
        if (c > 127) return 0;
        out[i] = (char)c;
        if (!c) return i != 0;
    }
    return 0;
}
static Library *find(const char *name)
{
    for (Library *p = libraries; p; p = p->next)
        if (strcmp(p->name, name) == 0) return p;
    return NULL;
}

int bbcp_kernel_load_library(long long address, int count)
{
    char name[256];
    if (!name8(name, address, count)) return 0;
    if (!strcmp(name,"bbcp-kernel")) return 1;
    if (find(name)) return 1;
    const char *path = name;
    char gdk_path[4096];
    /* GTK2 and GObject use different sonames on Quartz and ELF. Explicit
       full paths also support nonstandard installations and test fixtures. */
    if (!strcmp(name, "gtk2")) {
        path = getenv("BBCP_GTK2_LIBRARY");
        if (!path || !*path) {
#ifdef __APPLE__
            path = "libgtk-quartz-2.0.0.dylib";
#else
            path = "libgtk-x11-2.0.so.0";
#endif
        }
    } else if (!strcmp(name, "gdk2")) {
        path = getenv("BBCP_GDK2_LIBRARY");
        if (!path || !*path) {
            /* Match the configured GTK2 backend and installation directory.
               Do not combine a custom GTK with an unrelated system GDK. */
            const char *gtk = getenv("BBCP_GTK2_LIBRARY");
            const char *base = gtk ? strrchr(gtk, '/') : NULL;
            base = base ? base + 1 : gtk;
            if (base && !strncmp(base, "libgtk-", 7) &&
                strlen(gtk) < sizeof gdk_path) {
                memcpy(gdk_path, gtk, strlen(gtk) + 1);
                memcpy(gdk_path + (base - gtk), "libgdk", 6);
                path = gdk_path;
            } else {
#ifdef __APPLE__
                path = "libgdk-quartz-2.0.0.dylib";
#else
                path = "libgdk-x11-2.0.so.0";
#endif
            }
        }
    } else if (!strcmp(name, "gobject2")) {
        path = getenv("BBCP_GOBJECT_LIBRARY");
        if (!path || !*path) {
#ifdef __APPLE__
            path = "libgobject-2.0.0.dylib";
#else
            path = "libgobject-2.0.so.0";
#endif
        }
    } else if (!strcmp(name, "glib2")) {
        path = getenv("BBCP_GLIB_LIBRARY");
        if (!path || !*path) {
#ifdef __APPLE__
            path = "libglib-2.0.0.dylib";
#else
            path = "libglib-2.0.so.0";
#endif
        }
    } else if (!strcmp(name, "pango")) {
        path = getenv("BBCP_PANGO_LIBRARY");
        if (!path || !*path) {
#ifdef __APPLE__
            path = "libpango-1.0.0.dylib";
#else
            path = "libpango-1.0.so.0";
#endif
        }
    } else if (!strcmp(name, "cairo")) {
        path = getenv("BBCP_CAIRO_LIBRARY");
        if (!path || !*path) {
#ifdef __APPLE__
            path = "libcairo.2.dylib";
#else
            path = "libcairo.so.2";
#endif
        }
    } else if (!strcmp(name, "pangocairo")) {
        path = getenv("BBCP_PANGOCAIRO_LIBRARY");
        if (!path || !*path) {
#ifdef __APPLE__
            path = "libpangocairo-1.0.0.dylib";
#else
            path = "libpangocairo-1.0.so.0";
#endif
        }
    }
#ifdef __APPLE__
    /* Darwin's libm entry points are exported by libSystem. */
    if (!strcmp(name, "libSystem") || !strcmp(name, "libm"))
        path = "/usr/lib/libSystem.B.dylib";
#elif defined(__linux__)
    if (!strcmp(name, "libm")) path = "libm.so.6";
#endif
    Library *p = calloc(1, sizeof *p);
    if (!p) return 0;
    p->handle = dlopen(path, RTLD_NOW | RTLD_LOCAL);
    if (!p->handle) {
        const char *err = dlerror();
        fprintf(stderr, "BBCP: cannot load foreign library %s (%s): %s\n",
                name, path, err ? err : "unknown error");
        free(p); return 0;
    }
    memcpy(p->name, name, strlen(name) + 1);
    p->next = libraries;
    libraries = p;
    return 1;
}

long long bbcp_kernel_library_symbol(long long library, int library_count,
                                    long long symbol, int symbol_count)
{
    char lib[256], name[256];
    if (!name8(lib, library, library_count) ||
        !name8(name, symbol, symbol_count)) return 0;
    if (!strcmp(lib,"bbcp-kernel")) {
        long long address = bbcp_bootstrap_symbol(lib,name);
        if (!address) fprintf(stderr, "BBCP: missing builtin symbol %s.%s\n", lib,name);
        return address;
    }
    Library *p = find(lib);
    if (!p) return 0;
    dlerror();
    void *address = dlsym(p->handle, name);
    const char *err = dlerror();
    if (err) {
        fprintf(stderr, "BBCP: cannot resolve %s.%s: %s\n", lib,name,err);
        return 0;
    }
    return (long long)(uintptr_t)address;
}

/* GTK2 expose-event returns gboolean, whereas the native CP callback
 * subset currently supports only void with pointer-sized parameters.
 * Adapt exactly this signature, without storing a managed CP pointer.
 * The widget owns the connection; destroy it before unloading CP code. */
typedef void (*ExposeCallback)(void *, void *, void *);
static int gtk_expose(void *widget, void *event, void *data)
{
    ((ExposeCallback)data)(widget, event, NULL);
    return 1;
}

long long bbcp_gtk_connect_expose(long long widget, long long callback)
{
    Library *p = find("gobject2");
    if (!p || !widget || !callback) return 0;
    typedef void (*GCallback)(void);
    typedef void (*GClosureNotify)(void *, void *);
    typedef unsigned long (*Connect)(void *, const char *, GCallback,
                                    void *, GClosureNotify, int);
    Connect connect = (Connect)dlsym(p->handle, "g_signal_connect_data");
    if (!connect) return 0;
    return (long long)connect((void *)(uintptr_t)widget, "expose-event", (GCallback)gtk_expose,
                              (void *)(uintptr_t)callback, NULL, 0);
}

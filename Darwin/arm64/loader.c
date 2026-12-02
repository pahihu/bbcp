#define _XOPEN_SOURCE 700
#ifdef __APPLE__
#define _DARWIN_C_SOURCE
#endif

#include "loader.h"
#include "module.h"

#include <dlfcn.h>
#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef __APPLE__
#define MODULE_SUFFIX ".dylib"
#else
#define MODULE_SUFFIX ".so"
#endif

typedef struct Image Image;
struct Image {
    void *handle;
    const BbModule *module;
    Image *next;
};

typedef struct Loading Loading;
struct Loading {
    const char *name;
    const Loading *parent;
};

struct BbLoader {
    char *directory;
    Image *images;
    char error[512];
};

static int loader_active;

static void errorf(BbLoader *loader, const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    vsnprintf(loader->error, sizeof loader->error, fmt, args);
    va_end(args);
}

static int is_letter(unsigned char c)
{
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
}

static int is_identifier(const char *name)
{
    if (!name || !is_letter((unsigned char)*name)) {
        return 0;
    }
    for (const unsigned char *p = (const unsigned char *)name + 1; *p; ++p) {
        if (!is_letter(*p) && !(*p >= '0' && *p <= '9') && *p != '_') {
            return 0;
        }
    }
    return 1;
}

static int valid_module(const BbModule *module, const char *name)
{
    return module && module->abi == BBCP_MODULE_ABI &&
        module->name && strcmp(module->name, name) == 0 &&
        (!module->dependency_count || module->dependencies) &&
        (!module->import_count || (module->imports && module->slots)) &&
        (!module->export_count || module->exports) &&
        module->initialize && module->finalize;
}

static Image *find_image(const BbLoader *loader, const char *name)
{
    for (Image *image = loader->images; image; image = image->next) {
        if (strcmp(image->module->name, name) == 0) {
            return image;
        }
    }
    return NULL;
}

static const BbExport *find_export(const BbModule *module, const char *name)
{
    for (unsigned i = 0; i < module->export_count; ++i) {
        const BbExport *item = &module->exports[i];
        if (item->name && strcmp(item->name, name) == 0 && item->code) {
            return item;
        }
    }
    return NULL;
}

static void clear_slots(const BbModule *module)
{
    for (unsigned i = 0; i < module->import_count; ++i) {
        module->slots[i] = NULL;
    }
}

static void close_image(Image *image)
{
    image->module->finalize();
    clear_slots(image->module);
    dlclose(image->handle);
    free(image);
}

static void unload_until(BbLoader *loader, const Image *keep)
{
    while (loader->images != keep) {
        Image *image = loader->images;
        loader->images = image->next;
        close_image(image);
    }
}

static int depends_on(const BbModule *module, const char *name)
{
    for (unsigned i = 0; i < module->dependency_count; ++i) {
        if (strcmp(module->dependencies[i], name) == 0) {
            return 1;
        }
    }
    return 0;
}

static void *open_image(BbLoader *loader, const char *name)
{
    size_t size = strlen(loader->directory) + strlen(name) + sizeof MODULE_SUFFIX + 1;
    char *path = malloc(size);
    if (!path) {
        errorf(loader, "Out of memory loading %s", name);
        return NULL;
    }
    snprintf(path, size, "%s/%s" MODULE_SUFFIX, loader->directory, name);
    int flags = RTLD_NOW | RTLD_LOCAL;
#ifdef RTLD_FIRST
    flags |= RTLD_FIRST;
#endif
    void *handle = dlopen(path, flags);
    if (!handle) {
        const char *detail = dlerror();
        errorf(loader, "%s: %s", name, detail ? detail : "cannot open image");
    }
    free(path);
    return handle;
}

static int bind_imports(BbLoader *loader, const BbModule *module)
{
    for (unsigned i = 0; i < module->import_count; ++i) {
        const BbImport *need = &module->imports[i];
        if (!is_identifier(need->module) || !is_identifier(need->name)) {
            errorf(loader, "%s: invalid import name", module->name);
            return 0;
        }
        if (!depends_on(module, need->module)) {
            errorf(loader, "%s: undeclared dependency %s", module->name, need->module);
            return 0;
        }
        Image *supplier = find_image(loader, need->module);
        const BbExport *item = supplier ? find_export(supplier->module, need->name) : NULL;
        if (!item) {
            errorf(loader, "%s: missing %s.%s", module->name, need->module, need->name);
            return 0;
        }
        if (item->fingerprint != need->fingerprint) {
            errorf(loader, "%s: incompatible interface for %s.%s",
                   module->name, need->module, need->name);
            return 0;
        }
        module->slots[i] = item->code;
    }
    return 1;
}

static Image *load(BbLoader *loader, const char *name, const Loading *parent)
{
    if (!is_identifier(name)) {
        errorf(loader, "Invalid module name");
        return NULL;
    }
    Image *image = find_image(loader, name);
    if (image) {
        return image;
    }
    for (const Loading *entry = parent; entry; entry = entry->parent) {
        if (strcmp(entry->name, name) == 0) {
            errorf(loader, "Cyclic module import involving %s", name);
            return NULL;
        }
    }
    void *handle = open_image(loader, name);
    if (!handle) {
        return NULL;
    }
    const BbModule *module = dlsym(handle, BBCP_MODULE_SYMBOL);
    if (!valid_module(module, name)) {
        errorf(loader, "%s: invalid native module descriptor", name);
        dlclose(handle);
        return NULL;
    }
    image = malloc(sizeof *image);
    if (!image) {
        errorf(loader, "Out of memory loading %s", name);
        dlclose(handle);
        return NULL;
    }
    const Loading current = {name, parent};
    for (unsigned i = 0; i < module->dependency_count; ++i) {
        if (!load(loader, module->dependencies[i], &current)) {
            free(image);
            dlclose(handle);
            return NULL;
        }
    }
    if (!bind_imports(loader, module)) {
        clear_slots(module);
        free(image);
        dlclose(handle);
        return NULL;
    }
    module->initialize();
    *image = (Image){handle, module, loader->images};
    loader->images = image;
    return image;
}

BbLoader *bb_loader_create(const char *directory)
{
    if (loader_active) {
        errno = EBUSY;
        return NULL;
    }
    char *resolved = realpath(directory, NULL);
    if (!resolved) {
        return NULL;
    }
    BbLoader *loader = calloc(1, sizeof *loader);
    if (!loader) {
        free(resolved);
        return NULL;
    }
    loader_active = 1;
    loader->directory = resolved;
    return loader;
}

void bb_loader_destroy(BbLoader *loader)
{
    if (loader) {
        unload_until(loader, NULL);
        free(loader->directory);
        free(loader);
        loader_active = 0;
    }
}

int bb_loader_call(BbLoader *loader, const char *module, const char *command, int *result)
{
    loader->error[0] = '\0';
    if (!is_identifier(command)) {
        errorf(loader, "Invalid command name");
        return 0;
    }
    Image *previous = loader->images;
    Image *image = load(loader, module, NULL);
    if (!image) {
        unload_until(loader, previous);
        return 0;
    }
    const BbExport *item = find_export(image->module, command);
    if (!item || (item->command != BB_VOID_COMMAND && item->command != BB_INTEGER_COMMAND)) {
        errorf(loader, "%s.%s is not an exported command", module, command);
        unload_until(loader, previous);
        return 0;
    }
    if (item->command == BB_VOID_COMMAND) {
        item->code();
        *result = 0;
    } else {
        *result = ((int (*)(void))item->code)();
    }
    return 1;
}

int bb_loader_unload(BbLoader *loader, const char *module)
{
    loader->error[0] = '\0';
    if (!is_identifier(module)) {
        errorf(loader, "Invalid module name");
        return 0;
    }
    Image **link = &loader->images;
    while (*link && strcmp((*link)->module->name, module) != 0) {
        link = &(*link)->next;
    }
    if (!*link) {
        errorf(loader, "%s is not loaded", module);
        return 0;
    }
    for (Image *image = loader->images; image; image = image->next) {
        if (depends_on(image->module, module)) {
            errorf(loader, "%s is required by %s", module, image->module->name);
            return 0;
        }
    }
    Image *image = *link;
    *link = image->next;
    close_image(image);
    return 1;
}

const char *bb_loader_error(const BbLoader *loader)
{
    return loader->error;
}

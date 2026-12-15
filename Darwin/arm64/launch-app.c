/* Native LaunchServices entry point. Keep the installed bundle immutable;
 * the original Files implementation uses a writable working-directory root. */
#define _XOPEN_SOURCE 700
#define _DARWIN_C_SOURCE
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef __APPLE__
#include <mach-o/dyld.h>
#endif
static void fail(const char *message) { perror(message); exit(1); }
static void join(char *out, const char *a, const char *b) {
    if (snprintf(out, PATH_MAX, "%s/%s", a, b) >= PATH_MAX) {
        errno = ENAMETOOLONG; fail("BlackBox path");
    }
}
static void directory(const char *path) {
    struct stat s;
    if (mkdir(path, 0700) && errno != EEXIST) fail(path);
    if (lstat(path, &s) || !S_ISDIR(s.st_mode)) { errno = ENOTDIR; fail(path); }
}

/* A self-contained bundle (Dev/Arm64/bundle-gtk) carries its dylibs in
 * Contents/Frameworks and GTK data in Resources/gtk. Point the runtime at
 * them; explicit BBCP_*_LIBRARY overrides still win. */
static int exists(const char *path) { struct stat s; return !stat(path, &s); }
static void bundled_gtk(const char *macos, const char *cachedir) {
    char frameworks[PATH_MAX], gtk[PATH_MAX], path[PATH_MAX], cache[PATH_MAX];
    join(path, macos, "../Frameworks");
    if (!exists(path)) return;
    if (!realpath(path, frameworks)) fail("Frameworks");
    join(path, macos, "../Resources/gtk");
    if (!realpath(path, gtk)) fail("Resources/gtk");
    static const struct { const char *env, *file; } libs[] = {
        {"BBCP_GTK2_LIBRARY", "libgtk-quartz-2.0.0.dylib"},
        {"BBCP_GLIB_LIBRARY", "libglib-2.0.0.dylib"},
        {"BBCP_GOBJECT_LIBRARY", "libgobject-2.0.0.dylib"},
        {"BBCP_PANGO_LIBRARY", "libpango-1.0.0.dylib"},
        {"BBCP_PANGOCAIRO_LIBRARY", "libpangocairo-1.0.0.dylib"},
        {"BBCP_CAIRO_LIBRARY", "libcairo.2.dylib"},
        {"BBCP_GDK_PIXBUF_LIBRARY", "libgdk_pixbuf-2.0.0.dylib"}};
    for (size_t i = 0; i < sizeof libs / sizeof libs[0]; ++i) {
        join(path, frameworks, libs[i].file);
        if (setenv(libs[i].env, path, 0)) fail(libs[i].env);
    }
    setenv("GTK_EXE_PREFIX", gtk, 1);
    setenv("GTK_DATA_PREFIX", gtk, 1);
    setenv("GTK_PATH", gtk, 1);
    join(path, gtk, "loaders.cache"); setenv("GDK_PIXBUF_MODULE_FILE", path, 1);
    join(path, gtk, "lib/gio-modules"); setenv("GIO_MODULE_DIR", path, 1);
    join(path, gtk, "share"); setenv("XDG_DATA_DIRS", path, 1);
    join(path, gtk, "etc/fonts/fonts.conf"); setenv("FONTCONFIG_FILE", path, 1);
    join(path, gtk, "etc/fonts"); setenv("FONTCONFIG_PATH", path, 1);
    /* The input-method cache needs absolute paths, so write it per launch. */
    join(cache, cachedir, "gtk-immodules.cache");
    FILE *f = fopen(cache, "w");
    if (!f) fail(cache);
    fprintf(f, "\"%s/lib/gtk-2.0/2.10.0/immodules/im-quartz.so\"\n"
               "\"quartz\" \"Mac OS X Quartz\" \"gtk20\" \"\" \"ja:ko:zh:*\"\n\n", gtk);
    if (fclose(f)) fail(cache);
    setenv("GTK_IM_MODULE_FILE", cache, 1);
}
int main(int argc, char **argv) {
    (void)argc; (void)argv;
    char executable[PATH_MAX], macos[PATH_MAX], seed[PATH_MAX], parent[PATH_MAX],
         root[PATH_MAX], workspace[PATH_MAX], staging[PATH_MAX], command[PATH_MAX];
#ifdef __APPLE__
    char raw[PATH_MAX]; uint32_t len = sizeof raw;
    if (_NSGetExecutablePath(raw, &len) || !realpath(raw, executable)) fail("executable path");
#else
    if (!realpath(argv[0], executable)) fail("executable path");
#endif
    *strrchr(executable, '/') = 0;
    strcpy(macos, executable);
    join(seed, macos, "../Resources/BlackBox");
    join(command, macos, "bbcp-command.macho");
    const char *home = getenv("HOME");
    if (!home || !*home) { errno = EINVAL; fail("HOME"); }
    join(parent, home, "Library"); directory(parent);
    join(root, parent, "Application Support"); directory(root);
    join(parent, root, "BBCP"); directory(parent);
    /* Versioned root avoids overwriting the user's locally compiled modules. */
    join(root, seed, "image-id");
    FILE *id = fopen(root, "r");
    char version[65];
    if (!id || !fgets(version, sizeof version, id)) fail("image-id");
    fclose(id);
    if (strlen(version) != 64 || strspn(version, "0123456789abcdef") != 64) {
        errno = EINVAL; fail("image-id");
    }
    join(workspace, parent, version);
    bundled_gtk(macos, parent);
    struct stat st;
    if (lstat(workspace, &st)) {
        if (errno != ENOENT) fail(workspace);
        join(staging, parent, ".install-XXXXXX");
        if (!mkdtemp(staging)) fail("mkdtemp");
        pid_t child = fork();
        if (child < 0) fail("fork");
        if (!child) {
#ifdef __APPLE__
            execl("/usr/bin/ditto", "ditto", seed, staging, (char *)NULL);
#else
            execl("/bin/cp", "cp", "-R", seed, staging, (char *)NULL);
#endif
            _exit(127);
        }
        int status;
        if (waitpid(child, &status, 0) != child || !WIFEXITED(status) || WEXITSTATUS(status)) {
            errno = EIO; fail("copy BlackBox resources");
        }
#ifndef __APPLE__
        /* cp copies into the existing directory on Linux, unlike ditto. */
        join(root, staging, "BlackBox");
        if (rename(root, workspace)) fail("install BlackBox workspace");
        if (rmdir(staging)) fail(staging);
#else
        if (rename(staging, workspace)) fail("install BlackBox workspace");
#endif
    }
    if (lstat(workspace, &st) || !S_ISDIR(st.st_mode)) { errno = ENOTDIR; fail(workspace); }
    if (chdir(workspace)) fail(workspace);
    execl(command, command, "LinInit", (char *)NULL);
    fail(command);
}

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

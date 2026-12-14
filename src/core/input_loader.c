#include "bugshrink/bugshrink.h"

#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

bool read_bytes(const char *path, Bytes *output)
{
    int fd = open(path, O_RDONLY | O_CLOEXEC | O_NONBLOCK);
    if (fd < 0) return false;
    struct stat info;
    bool ok = !fstat(fd, &info) && S_ISREG(info.st_mode);
    if (!ok) errno = EINVAL;
    unsigned char block[8192];
    while (ok) {
        ssize_t count = read(fd, block, sizeof(block));
        if (count < 0 && errno == EINTR) continue;
        if (count < 0) { ok = false; break; }
        if (!count) break;
        if (!bytes_add(output, block, (size_t)count)) { errno = ENOMEM; ok = false; }
    }
    int saved = errno;
    if (close(fd) && ok) return false;
    errno = saved;
    return ok && bytes_add(output, NULL, 0);
}

static bool write_all(int fd, const Bytes *bytes)
{
    size_t at = 0;
    while (at < bytes->len) {
        size_t block = bytes->len - at;
        if (block > 65536) block = 65536;
        ssize_t count = write(fd, bytes->data + at, block);
        if (count < 0 && errno == EINTR) continue;
        if (count <= 0) return false;
        at += (size_t)count;
    }
    return true;
}

bool write_bytes(const char *path, const Bytes *bytes)
{
    int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK, 0600);
    if (fd < 0) return false;
    bool ok = write_all(fd, bytes);
    if (close(fd)) ok = false;
    return ok;
}

bool atomic_output(const char *path, const Bytes *bytes, bool replace)
{
    Bytes name = {0};
    if (!bytes_add(&name, path, strlen(path)) || !bytes_add(&name, ".tmp.XXXXXX", 11)) {
        bytes_free(&name);
        errno = ENOMEM;
        return false;
    }
    char *temp = (char *)name.data;
    int fd = mkstemp(temp);
    if (fd < 0) { bytes_free(&name); return false; }
    bool ok = write_all(fd, bytes) && fsync(fd) == 0;
    if (close(fd)) ok = false;
    if (ok) ok = (replace ? rename(temp, path) : link(temp, path)) == 0;
    int saved = errno;
    unlink(temp);
    bytes_free(&name);
    errno = saved;
    return ok;
}

static char *resolved_name(const char *path)
{
    char *name = realpath(path, NULL);
    if (name) return name;
    const char *slash = strrchr(path, '/');
    const char *base = slash ? slash + 1 : path;
    char *directory = slash ? strndup(path, slash == path ? 1u : (size_t)(slash - path)) : strdup(".");
    if (!directory) return NULL;
    char *parent = realpath(directory, NULL);
    free(directory);
    if (!parent) return NULL;
    Bytes joined = {0};
    bool ok = bytes_add(&joined, parent, strlen(parent)) && bytes_add(&joined, "/", 1) &&
              bytes_add(&joined, base, strlen(base));
    free(parent);
    if (!ok) bytes_free(&joined);
    return (char *)joined.data;
}

bool paths_alias(const char *a, const char *b)
{
    if (!a || !b) return false;
    if (!strcmp(a, b)) return true;
    struct stat x, y;
    if (!stat(a, &x) && !stat(b, &y) && x.st_dev == y.st_dev && x.st_ino == y.st_ino) return true;
    char *name_a = resolved_name(a), *name_b = resolved_name(b);
    bool same = name_a && name_b && !strcmp(name_a, name_b);
    free(name_a);
    free(name_b);
    return same;
}

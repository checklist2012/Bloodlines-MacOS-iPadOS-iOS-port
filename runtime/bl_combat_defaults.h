#pragma once
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>

#define BL_COMBAT_BINDS "bind \"MOUSE1\" \"+attack\"\n" \
                        "bind \"MOUSE2\" \"+attack2\"\n" \
                        "bind \"f\" \"+feed\"\n"
static const char bl_combat_suffix[] = "\n// Bloodlines port: enforced combat bindings v3\n" BL_COMBAT_BINDS;

// Preserve the complete source, append our commands last, and replace only the
// writable overlay. Same-file config updates are idempotent on every launch.
static inline int bl_combat_cfg(const char *source, const char *dest)
{
    FILE *in = source ? fopen(source, "rb") : NULL;
    if (source && !in) return -1;
    struct stat st;
    if (in && (fstat(fileno(in), &st) || !S_ISREG(st.st_mode))) { if (in) fclose(in); return -1; }
    char suffix[sizeof bl_combat_suffix - 1];
    int has_suffix = 0;
    if (in && st.st_size >= (off_t)sizeof suffix && fseeko(in, -(off_t)sizeof suffix, SEEK_END) == 0)
        has_suffix = fread(suffix, 1, sizeof suffix, in) == sizeof suffix &&
                     !memcmp(suffix, bl_combat_suffix, sizeof suffix);
    if (has_suffix && !strcmp(source, dest) && (st.st_mode & S_IWUSR)) { fclose(in); return 0; }
    if (in && fseeko(in, 0, SEEK_SET)) { if (in) fclose(in); return -1; }
    char tmp[4096];
    int n = snprintf(tmp, sizeof tmp, "%s.combat-tmp-XXXXXX", dest);
    if (n < 0 || (size_t)n >= sizeof tmp) { if (in) fclose(in); errno = ENAMETOOLONG; return -1; }
    int fd = mkstemp(tmp);
    if (fd < 0) { if (in) fclose(in); return -1; }
    FILE *out = fdopen(fd, "wb");
    if (!out) { if (in) fclose(in); close(fd); unlink(tmp); return -1; }
    char buf[8192]; size_t got; int bad = 0;
    while (in && (got = fread(buf, 1, sizeof buf, in)) != 0)
        if (fwrite(buf, 1, got, out) != got) { bad = 1; break; }
    if (in) { if (ferror(in)) bad = 1; fclose(in); }
    else if (fputs("exec config_default.cfg\n", out) == EOF) bad = 1;
    if (!bad && !has_suffix && fwrite(bl_combat_suffix, 1, sizeof suffix, out) != sizeof suffix) bad = 1;
    if (fflush(out) || fsync(fd)) bad = 1;
    if (fclose(out)) bad = 1;
    if (bad || rename(tmp, dest)) { int err = errno; unlink(tmp); errno = err ? err : EIO; return -1; }
    return 1;
}

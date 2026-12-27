#pragma once
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define BL_COMBAT_BINDS "bind \"MOUSE1\" \"+attack\"\n" \
                        "bind \"MOUSE2\" \"+attack2\"\n"
static const char bl_combat_suffix[] = "\n// Bloodlines port: enforced combat bindings v2\n" BL_COMBAT_BINDS;

// Preserve the complete source, append our commands last, and replace only the
// writable overlay. Same-file config updates are idempotent on every launch.
static inline int bl_combat_cfg(const char *source, const char *dest)
{
    FILE *in = fopen(source, "rb");
    if (!in) return -1;
    struct stat st;
    if (fstat(fileno(in), &st) || !S_ISREG(st.st_mode)) { fclose(in); return -1; }
    char suffix[sizeof bl_combat_suffix - 1];
    int has_suffix = 0;
    if (st.st_size >= (off_t)sizeof suffix && fseeko(in, -(off_t)sizeof suffix, SEEK_END) == 0)
        has_suffix = fread(suffix, 1, sizeof suffix, in) == sizeof suffix &&
                     !memcmp(suffix, bl_combat_suffix, sizeof suffix);
    if (has_suffix && !strcmp(source, dest)) { fclose(in); return 0; }
    if (fseeko(in, 0, SEEK_SET)) { fclose(in); return -1; }
    char tmp[4096];
    int n = snprintf(tmp, sizeof tmp, "%s.combat-tmp-XXXXXX", dest);
    if (n < 0 || (size_t)n >= sizeof tmp) { fclose(in); errno = ENAMETOOLONG; return -1; }
    int fd = mkstemp(tmp);
    if (fd < 0) { fclose(in); return -1; }
    FILE *out = fdopen(fd, "wb");
    if (!out) { fclose(in); close(fd); unlink(tmp); return -1; }
    char buf[8192]; size_t got; int bad = 0;
    while ((got = fread(buf, 1, sizeof buf, in)) != 0)
        if (fwrite(buf, 1, got, out) != got) { bad = 1; break; }
    if (ferror(in)) bad = 1;
    fclose(in);
    if (!bad && !has_suffix && fwrite(bl_combat_suffix, 1, sizeof suffix, out) != sizeof suffix) bad = 1;
    if (fflush(out) || fsync(fd)) bad = 1;
    if (fclose(out)) bad = 1;
    if (bad || rename(tmp, dest)) { unlink(tmp); return -1; }
    return 1;
}

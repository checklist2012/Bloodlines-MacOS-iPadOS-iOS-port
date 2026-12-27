#pragma once
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>

// One-time migration for existing and fresh configs. Do not reset other keys,
// modify autoexec, or touch the original installation. Last bind wins in cfg.
// A separate versioned marker survives the engine rewriting config.cfg.
static inline int bl_repair_combat_bindings(const char *config, const char *marker)
{
    if (access(marker, F_OK) == 0 && access(config, F_OK) == 0) return 0;
    FILE *in = fopen(config, "rb");
    if (!in) return -1; // never create a partial desktop cfg from nothing
    char tmp[4096];
    int n = snprintf(tmp, sizeof tmp, "%s.combat-tmp-XXXXXX", config);
    if (n < 0 || (size_t)n >= sizeof tmp) { fclose(in); errno = ENAMETOOLONG; return -1; }
    int fd = mkstemp(tmp);
    if (fd < 0) { fclose(in); return -1; }
    FILE *out = fdopen(fd, "wb");
    if (!out) { fclose(in); close(fd); unlink(tmp); return -1; }
    char buf[8192];
    size_t got;
    int bad = 0;
    while ((got = fread(buf, 1, sizeof buf, in)) != 0)
        if (fwrite(buf, 1, got, out) != got) { bad = 1; break; }
    if (ferror(in)) bad = 1;
    fclose(in);
    static const char repair[] = "\n// Bloodlines port: attack binding repair v1\n"
                                 "bind \"MOUSE1\" \"+attack\"\n"
                                 "bind \"MOUSE2\" \"+attack2\"\n";
    if (!bad && fwrite(repair, 1, sizeof repair - 1, out) != sizeof repair - 1) bad = 1;
    if (fflush(out) || fsync(fd)) bad = 1;
    if (fclose(out)) bad = 1;
    if (bad || rename(tmp, config)) { unlink(tmp); return -1; }
    int flag = open(marker, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0600);
    if (flag < 0) return -1;
    int ok = write(flag, "1\n", 2) == 2;
    if (close(flag)) ok = 0;
    if (!ok) { unlink(marker); return -1; }
    return 1;
}

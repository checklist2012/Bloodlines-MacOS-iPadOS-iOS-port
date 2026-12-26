// Test the iOS log file mechanics without UIKit or any game inputs.
#include "bl_file_log.h"
#include <assert.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>

static void run(const char *current, const char *previous, const char *label)
{
    pid_t pid = fork();
    assert(pid >= 0);
    if (!pid) {
        if (bl_start_file_log(current, previous)) _exit(1);
        printf("stdout %s\n", label);
        fprintf(stderr, "stderr %s\n", label);
        static const char raw[] = "raw crash marker\n";
        if (write(STDERR_FILENO, raw, sizeof raw - 1) != sizeof raw - 1) _exit(2);
        // No normal exit or stdio flush: earlier writes still survive.
        kill(getpid(), SIGKILL);
        _exit(3);
    }
    int status;
    assert(waitpid(pid, &status, 0) == pid);
    assert(WIFSIGNALED(status) && WTERMSIG(status) == SIGKILL);
}

static void check(const char *path, const char *label)
{
    char expected[128], actual[128];
    snprintf(expected, sizeof expected, "stdout %s\nstderr %s\nraw crash marker\n", label, label);
    FILE *f = fopen(path, "rb");
    assert(f);
    size_t n = fread(actual, 1, sizeof actual - 1, f);
    actual[n] = 0;
    assert(feof(f) && fclose(f) == 0);
    assert(!strcmp(actual, expected));
}

int main(void)
{
    char dir[] = "/tmp/bl-log-XXXXXX";
    assert(mkdtemp(dir));
    char current[256], previous[256];
    snprintf(current, sizeof current, "%s/vamplog.txt", dir);
    snprintf(previous, sizeof previous, "%s/vamplog.previous.txt", dir);
    run(current, previous, "first");
    check(current, "first");
    assert(access(previous, F_OK) != 0);
    run(current, previous, "second");
    check(current, "second");
    check(previous, "first");
    assert(unlink(current) == 0 && unlink(previous) == 0 && rmdir(dir) == 0);
    puts("file logging checks passed");
}

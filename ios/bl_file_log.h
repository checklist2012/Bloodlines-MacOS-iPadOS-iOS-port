#ifndef BL_FILE_LOG_H
#define BL_FILE_LOG_H

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <unistd.h>

// Keep one previous run. Start a fresh log only when Start is pressed, not when
// the app is reopened to recover its report. Both descriptors share an append
// file so plain printf, stderr and crash-handler write(2) survive _exit/SIGKILL
// (once written to the kernel, no asynchronous logging queue is involved).
static inline int bl_start_file_log(const char *current, const char *previous)
{
    fflush(stdout);
    fflush(stderr);
    if (rename(current, previous) != 0 && errno != ENOENT) return -1;
    int fd = open(current, O_WRONLY | O_CREAT | O_APPEND | O_CLOEXEC, 0600);
    if (fd < 0) return -1;
    if (dup2(fd, STDOUT_FILENO) < 0 || dup2(fd, STDERR_FILENO) < 0) {
        int err = errno;
        if (fd > STDERR_FILENO) close(fd);
        errno = err;
        return -1;
    }
    if (fd > STDERR_FILENO) close(fd);
    clearerr(stdout);
    clearerr(stderr);
    setvbuf(stdout, NULL, _IONBF, 0);
    setvbuf(stderr, NULL, _IONBF, 0);
    return 0;
}
#endif

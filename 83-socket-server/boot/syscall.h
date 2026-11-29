#ifndef SYSCALL_H
#define SYSCALL_H

#include "console.h"
#include "interrupts.h"

enum {
    SYS_READ         = 0,
    SYS_WRITE        = 1,
    SYS_OPEN         = 2,
    SYS_CLOSE        = 3,
    SYS_STAT         = 4,
    SYS_FSTAT        = 5,
    SYS_LSTAT        = 6,
    SYS_LSEEK        = 8,
    SYS_ACCESS       = 21,
    SYS_FCNTL        = 72,
    SYS_RT_SIGACTION   = 13,
    SYS_RT_SIGPROCMASK = 14,
    SYS_RT_SIGRETURN   = 15,
    SYS_MMAP         = 9,
    SYS_MPROTECT     = 10,
    SYS_MUNMAP       = 11,
    SYS_BRK          = 12,
    SYS_IOCTL        = 16,
    SYS_WRITEV       = 20,
    SYS_PIPE         = 22,
    SYS_DUP2         = 33,
    SYS_GETPID       = 39,
    SYS_SOCKET       = 41,
    SYS_CONNECT      = 42,
    SYS_ACCEPT       = 43,
    SYS_SHUTDOWN     = 48,
    SYS_BIND         = 49,
    SYS_LISTEN       = 50,
    SYS_GETSOCKNAME  = 51,
    SYS_GETPEERNAME  = 52,
    SYS_SETSOCKOPT   = 54,
    SYS_CLONE        = 56,
    SYS_FORK         = 57,
    SYS_EXECVE       = 59,
    SYS_EXIT         = 60,
    SYS_WAIT4        = 61,
    SYS_UNAME        = 63,
    SYS_GETUID       = 102,
    SYS_GETCWD       = 79,
    SYS_CHDIR        = 80,
    SYS_MKDIR        = 83,
    SYS_UNLINK       = 87,
    SYS_SYMLINK      = 88,
    SYS_READLINK     = 89,
    SYS_ARCH_PRCTL   = 158,
    SYS_SET_TID_ADDRESS = 218,
    SYS_GETDENTS64   = 217,
    SYS_EXIT_GROUP   = 231,
    SYS_ACCEPT4      = 288,
    SYS_UTIMENSAT    = 280
};

extern u64 syscall_kernel_rsp;

void syscall_dispatch(struct interrupt_frame *frame);
void syscall_entry(void);

#endif

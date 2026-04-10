#include <sys/ptrace.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <sys/user.h>
#include <sys/syscall.h>
#include <signal.h>
#include <unistd.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "syscallent.h"
#define ARG_MIN 2
#define SYSCALL_MIN 0

static const char *lookup_syscall_name(long sc) {
    if (sc >= SYSCALL_MIN && sc < SYSCALL_TABLE_SIZE) {
        if (syscall_table[sc] != NULL)
            return syscall_table[sc];
    }
    return "UNKNOWN_SYSCALL";
}

static void launch_child(char *argv[]) {
    if (ptrace(PTRACE_TRACEME, 0, NULL, NULL) == -1) {
        perror("ptrace(TRACEME)");
        exit(EXIT_FAILURE);
    }
    execvp(argv[1], &argv[1]);
    perror("execvp");
    exit(EXIT_FAILURE);
}

static void trace_syscall(pid_t pid, int *inside_syscall) {
    struct user_regs_struct regs;
    if (ptrace(PTRACE_GETREGS, pid, NULL, &regs) < 0) {
        perror("ptrace(GETREGS)");
        return;
    }
    if (*inside_syscall == 0) {
        long id = regs.orig_rax;
        const char *name = lookup_syscall_name(id);
        if (strcmp(name, "UNKNOWN_SYSCALL") == 0)
            fprintf(stderr, "%s(%ld) -> ", name, id);
        else
            fprintf(stderr, "%s -> ", name);

        *inside_syscall = 1;
    } else {
        fprintf(stderr, "%ld\n", (long)regs.rax);
        *inside_syscall = 0;
    }
}

static void tracer_main(pid_t pid) {
    int status = 0;
    int syscall_flag = 0;
    waitpid(pid, &status, 0);

    while (1) {
        if (ptrace(PTRACE_SYSCALL, pid, NULL, NULL) == -1) {
            perror("ptrace(SYSCALL)");
            break;
        }
        if (waitpid(pid, &status, 0) == -1) {
            perror("waitpid");
            break;
        }
        if (WIFEXITED(status)) {
            fprintf(stderr, "*** proceso termino con código %d \n",
                    WEXITSTATUS(status));
            break;
        }
        if (WIFSTOPPED(status) && WSTOPSIG(status) == SIGTRAP) {
            trace_syscall(pid, &syscall_flag);
        }
    }
}

int main(int argc, char *argv[]) {
    if (argc < ARG_MIN) {
        return EXIT_FAILURE;
    }
    pid_t pid = fork();
    if (pid < 0) {
        perror("fork");
        return EXIT_FAILURE;
    }

    if (pid == 0) {
        launch_child(argv);
    } else {
        tracer_main(pid);
    }
    return EXIT_SUCCESS;
}

#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <errno.h>
#include <signal.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <limits.h>

typedef struct { long cpu, file, fd; char **args; } Config;
static volatile sig_atomic_t child_pid = 0;

int parse_arguments(int argc, char *argv[], Config *c) {
    int opt; char *end; long n;
    while ((opt = getopt(argc, argv, "+c:f:n:")) != -1) {
        if (opt != 'c' && opt != 'f' && opt != 'n') return -1;
        errno = 0; n = strtol(optarg, &end, 10);
        if (errno || end == optarg || *end || n <= 0 || n == LONG_MAX) return -1;
        if (opt == 'c') c->cpu = n;
        else if (opt == 'f') c->file = n;
        else c->fd = n;
    }
    c->args = argv + optind;
    return 0;
}
int validate_limits(const Config *c) {
    return (!c->args || !c->args[0] || c->fd == 0 ||
            (c->cpu < 0 && c->file < 0 && c->fd < 0)) ? -1 : 0;
}
pid_t create_process(void) { return fork(); }
int set_cpu_limit(rlim_t seconds) {
    struct rlimit r = {seconds, seconds + 1};
    return setrlimit(RLIMIT_CPU, &r);
}
int set_file_limit(rlim_t bytes) {
    struct rlimit r = {bytes, bytes}; return setrlimit(RLIMIT_FSIZE, &r);
}
int set_fd_limit(rlim_t count) {
    struct rlimit r = {count, count}; return setrlimit(RLIMIT_NOFILE, &r);
}
void handle_error(const char *message) { perror(message); }
void execute_command(char *args[]) {
    execvp(args[0], args); handle_error("execvp"); _exit(127);
}
void print_result(int status) {
    if (WIFEXITED(status)) printf("[LimitRun] Exit code: %d\n", WEXITSTATUS(status));
    else if (WIFSIGNALED(status)) {
        int s = WTERMSIG(status);
        printf("[LimitRun] Terminated by signal: %d", s);
        if (s == SIGXCPU) printf(" (CPU limit)");
        else if (s == SIGXFSZ) printf(" (file size limit)");
        printf("\n");
    }
}
int wait_for_child(pid_t pid, int *status) {
    pid_t r; do { r = waitpid(pid, status, 0); } while (r == -1 && errno == EINTR);
    return r == -1 ? -1 : 0;
}
void handle_signal(int signo) {
    int saved = errno;
    if (child_pid > 0) kill((pid_t)child_pid, signo);
    errno = saved;
}
int main(int argc, char *argv[]) {
    Config c = {-1, -1, -1, NULL}; int status;
    if (parse_arguments(argc, argv, &c) || validate_limits(&c)) {
        fprintf(stderr, "Usage: %s [-c seconds] [-f bytes] [-n count] -- command [args...]\n", argv[0]);
        return 2;
    }
    sigset_t block, old; struct sigaction sa = {0}, def = {0};
    sigemptyset(&block); sigaddset(&block, SIGINT); sigaddset(&block, SIGTERM);
    if (sigprocmask(SIG_BLOCK, &block, &old) == -1) { handle_error("sigprocmask"); return 1; }
    sa.sa_handler = handle_signal; sa.sa_mask = block;
    if (sigaction(SIGINT, &sa, NULL) == -1 || sigaction(SIGTERM, &sa, NULL) == -1) { handle_error("sigaction"); return 1; }
    pid_t pid = create_process();
    if (pid == -1) { handle_error("fork"); return 1; }
    if (pid == 0) {
        def.sa_handler = SIG_DFL; sigemptyset(&def.sa_mask);
        if (sigaction(SIGINT, &def, NULL) == -1 || sigaction(SIGTERM, &def, NULL) == -1 || sigprocmask(SIG_SETMASK, &old, NULL) == -1) { handle_error("signal setup"); _exit(126); }
        if ((c.cpu > 0 && set_cpu_limit(c.cpu) == -1) ||
            (c.file > 0 && set_file_limit(c.file) == -1) ||
            (c.fd > 0 && set_fd_limit(c.fd) == -1)) { handle_error("setrlimit"); _exit(126); }
        execute_command(c.args);
    }
    child_pid = pid;
    printf("[LimitRun] Child PID: %ld\n", (long)pid); fflush(stdout);
    if (sigprocmask(SIG_SETMASK, &old, NULL) == -1) { handle_error("sigprocmask"); kill(pid, SIGKILL); wait_for_child(pid, &status); return 1; }
    if (wait_for_child(pid, &status) == -1) { handle_error("waitpid"); return 1; }
    child_pid = 0; print_result(status);
    return WIFEXITED(status) ? WEXITSTATUS(status) : 128 + WTERMSIG(status);
}

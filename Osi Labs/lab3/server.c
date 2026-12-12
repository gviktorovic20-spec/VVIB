#include "ipc.h"
#include <signal.h>
#include <sys/wait.h>
#include <time.h>

static volatile sig_atomic_t interrupted;
static void stop(int sig) { interrupted = sig; }

// 1 — строка, 0 — EOF, -1 — ошибка, -2 — строка слишком длинная.
static int read_line(char *s, size_t cap, size_t *len) {
    size_t n = 0;
    int overflow = 0;
    for (;;) {
        if (interrupted) { errno = EINTR; return -1; }
        char ch;
        ssize_t r = read(STDIN_FILENO, &ch, 1);
        if (r < 0 && errno == EINTR) continue;
        if (r < 0) return -1;
        if (!r && !n && !overflow) return 0;
        if (!r || ch == '\n') break;
        if (n < cap - 1) s[n++] = ch;
        else overflow = 1;
    }
    if (overflow) return -2;
    if (n && s[n-1] == '\r') --n;
    s[n] = 0;
    *len = n;
    return 1;
}

// Пока ответа нет, раз в секунду проверяем, жив ли client.
static int response(Channel *c, pid_t pid) {
    for (;;) {
        if (interrupted) { errno = EINTR; return -1; }
        struct timespec until;
        if (clock_gettime(CLOCK_REALTIME, &until) < 0) return -1;
        ++until.tv_sec;
        if (sem_timedwait(c->reply, &until) == 0) break;
        if (errno == EINTR) continue;
        if (errno != ETIMEDOUT) return -1;
        siginfo_t info = {0};
        if (waitid(P_PID, pid, &info, WEXITED | WNOHANG | WNOWAIT) < 0) return -1;
        if (info.si_pid) {
            if (sem_trywait(c->reply) == 0) break;
            errno = ECHILD;
            return -1;
        }
    }
    if (c->msg->status == FAILED) { errno = c->msg->error; return -1; }
    return 0;
}

static int exchange(Channel *c, pid_t pid) {
    Message *m = c->msg;
    if (response(c, pid) < 0) { perror("client startup/output file"); return 1; }
    for (;;) {
        int r = read_line(m->line, CAP, &m->len);
        if (r == -2) { fprintf(stderr, "error: line exceeds %d bytes\n", CAP-1); continue; }
        if (r < 0) { perror("read"); return 1; }
        m->status = r ? READY : STOP;
        if (sem_post(c->request) < 0) { perror("sem_post request"); return 1; }
        if (!r) return 0;
        if (response(c, pid) < 0) { perror("client response/write"); return 1; }
        if (m->status == INVALID) {
            const char prefix[] = "error: must start with uppercase: ";
            if (write_all(1, prefix, sizeof(prefix)-1) < 0 ||
                write_all(1, m->line, m->len) < 0 || write_all(1, "\n", 1) < 0) {
                perror("write stdout");
                return 1;
            }
        }
    }
}

int main(void) {
    char path[4096], base[NAME_CAP];
    size_t size;
    struct sigaction action = {0};
    action.sa_handler = stop;
    sigemptyset(&action.sa_mask);
    if (sigaction(SIGINT, &action, NULL) || sigaction(SIGTERM, &action, NULL) ||
        sigaction(SIGPIPE, &action, NULL)) { perror("sigaction"); return 1; }
    if (isatty(0)) fprintf(stderr, "Output filename, then lines. Ctrl+D to finish.\n");
    int r = read_line(path, sizeof(path), &size);
    if (r == -1) { perror("read filename"); return 1; }
    if (r != 1 || !size) { fprintf(stderr, "empty or too long filename\n"); return 1; }
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) < 0) { perror("clock_gettime"); return 1; }
    snprintf(base, sizeof(base), "/os3v15_%ld_%ld_%ld", (long)getpid(), (long)ts.tv_sec, ts.tv_nsec);
    Channel c = {0};
    int rc = 1;
    if (connect_channel(&c, base, 1) < 0) { perror("server IPC"); goto done; }
    pid_t pid = fork();
    if (pid < 0) { perror("fork"); goto done; }
    if (!pid) {
        execl("./client", "client", base, path, (char *)NULL);
        perror("exec ./client");
        _exit(127);
    }
    rc = exchange(&c, pid);
    if (rc && kill(pid, SIGTERM) < 0 && errno != ESRCH) perror("kill");
    int status;
    pid_t w;
    do { w = waitpid(pid, &status, 0); } while (w < 0 && errno == EINTR);
    if (w < 0) { perror("waitpid"); rc = 1; }
    else if (!WIFEXITED(status) || WEXITSTATUS(status)) rc = 1;
done:
    return disconnect_channel(&c) || rc;
}

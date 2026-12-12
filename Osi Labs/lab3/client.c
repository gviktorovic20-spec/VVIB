#include "ipc.h"
#include <signal.h>
#include <sys/prctl.h>

static int process(Channel *c, const char *path) {
    Message *m = c->msg;
    int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    int rc = 1;
    // Первый ответ сообщает, удалось ли открыть выходной файл.
    m->error = fd < 0 ? errno : 0;
    m->status = fd < 0 ? FAILED : READY;
    if (sem_post(c->reply) < 0) { perror("sem_post ready"); goto done; }
    if (fd < 0) return 1;
    for (;;) {
        int r;
        do { r = sem_wait(c->request); } while (r < 0 && errno == EINTR);
        if (r < 0) { perror("sem_wait"); break; }
        if (m->status == STOP) { rc = 0; break; }
        if (!m->len || m->line[0] < 'A' || m->line[0] > 'Z') {
            m->status = INVALID;
        } else if (write_all(fd, m->line, m->len) < 0 || write_all(fd, "\n", 1) < 0) {
            m->error = errno;
            m->status = FAILED;
        } else {
            m->status = SAVED;
        }
        int failed = m->status == FAILED;
        if (sem_post(c->reply) < 0) { perror("sem_post reply"); break; }
        if (failed) break;
    }
done:
    if (fd >= 0 && close(fd) < 0) { perror("close output"); rc = 1; }
    return rc;
}

int main(int argc, char **argv) {
    if (argc != 3) { fprintf(stderr, "Start ./server instead.\n"); return 1; }
    // Не оставляем процесс ждать семафор после гибели родителя.
    if (prctl(PR_SET_PDEATHSIG, SIGTERM) < 0) { perror("prctl"); return 1; }
    Channel c = {0};
    int rc = 1;
    if (connect_channel(&c, argv[1], 0) < 0) perror("client IPC");
    else rc = process(&c, argv[2]);
    return disconnect_channel(&c) || rc;
}

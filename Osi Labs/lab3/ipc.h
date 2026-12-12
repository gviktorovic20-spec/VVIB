#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <fcntl.h>
#include <semaphore.h>
#include <stdio.h>
#include <sys/mman.h>
#include <unistd.h>

enum { CAP = 1024, NAME_CAP = 96 };
enum Status { READY, SAVED, INVALID, FAILED, STOP };
typedef struct {
    enum Status status;
    int error;
    size_t len;
    char line[CAP];
} Message;

typedef struct {
    char name[3][NAME_CAP];
    Message *msg;
    sem_t *request, *reply;
    int owned;
} Channel;

// Имя объекта памяти и два имени семафоров одной пары.
static int connect_channel(Channel *c, const char *base, int create) {
    const char *suffix[] = {"_mem", "_request", "_reply"};
    for (int i = 0; i < 3; ++i) {
        int n = snprintf(c->name[i], NAME_CAP, "%s%s", base, suffix[i]);
        if (n < 0 || n >= NAME_CAP) { errno = ENAMETOOLONG; return -1; }
    }
    int flags = create ? O_CREAT | O_EXCL : 0;
    int fd = shm_open(c->name[0], O_RDWR | flags, 0600);
    if (fd < 0) return -1;
    if (create) {
        c->owned = 1;
        if (ftruncate(fd, sizeof(Message)) < 0) {
            int e = errno;
            close(fd);
            errno = e;
            return -1;
        }
    }
    void *p = mmap(NULL, sizeof(Message), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    int e = errno;
    int rc = close(fd);
    if (p == MAP_FAILED) { errno = e; return -1; }
    c->msg = p;
    if (rc < 0) return -1;
    c->request = sem_open(c->name[1], flags, 0600, 0);
    if (c->request == SEM_FAILED) return -1;
    if (create) c->owned = 2;
    c->reply = sem_open(c->name[2], flags, 0600, 0);
    if (c->reply == SEM_FAILED) return -1;
    if (create) c->owned = 3;
    return 0;
}

static int disconnect_channel(Channel *c) {
    int bad = 0;
    if (c->request && sem_close(c->request) < 0) { perror("sem_close request"); bad = 1; }
    if (c->reply && sem_close(c->reply) < 0) { perror("sem_close reply"); bad = 1; }
    if (c->msg && munmap(c->msg, sizeof(Message)) < 0) { perror("munmap"); bad = 1; }
    // Удаляет имена только создавший их процесс.
    for (int i = c->owned - 1; i >= 0; --i) {
        int rc = i ? sem_unlink(c->name[i]) : shm_unlink(c->name[i]);
        if (rc < 0) { perror(c->name[i]); bad = 1; }
    }
    return bad;
}

static int write_all(int fd, const char *s, size_t n) {
    while (n) {
        ssize_t k = write(fd, s, n);
        if (k < 0 && errno == EINTR) continue;
        if (k <= 0) { if (!k) errno = EIO; return -1; }
        s += k;
        n -= (size_t)k;
    }
    return 0;
}

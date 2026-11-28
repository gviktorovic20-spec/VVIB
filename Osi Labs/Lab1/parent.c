#include <unistd.h>
#include <stdlib.h>
#include <sys/wait.h>

int main(void) {
    char fname[256];
    int flen = 0;
    char ch;

    while (1) {
        ssize_t rd = read(STDIN_FILENO, &ch, 1);
        if (rd < 0) {
            const char msg[] = "read filename error\n";
            write(STDERR_FILENO, msg, sizeof(msg) - 1);
            exit(1);
        }
        if (rd == 0 || ch == '\n') {
            break;
        }
        if (flen < (int)sizeof(fname) - 1) {
            fname[flen] = ch;
            flen++;
        }
    }
    fname[flen] = '\0';

    if (flen == 0) {
        const char msg[] = "empty filename\n";
        write(STDERR_FILENO, msg, sizeof(msg) - 1);
        exit(1);
    }

    int p1[2];
    int p2[2];
    if (pipe(p1) < 0) {
        const char msg[] = "pipe1 error\n";
        write(STDERR_FILENO, msg, sizeof(msg) - 1);
        exit(1);
    }
    if (pipe(p2) < 0) {
        const char msg[] = "pipe2 error\n";
        write(STDERR_FILENO, msg, sizeof(msg) - 1);
        close(p1[0]);
        close(p1[1]);
        exit(1);
    }

    pid_t pid = fork();
    if (pid < 0) {
        const char msg[] = "fork error\n";
        write(STDERR_FILENO, msg, sizeof(msg) - 1);
        close(p1[0]);
        close(p1[1]);
        close(p2[0]);
        close(p2[1]);
        exit(1);
    }

    if (pid == 0) {
        close(p1[1]);
        close(p2[0]);

        if (dup2(p1[0], STDIN_FILENO) < 0) {
            const char msg[] = "child dup2 error\n";
            write(p2[1], msg, sizeof(msg) - 1);
            close(p1[0]);
            close(p2[1]);
            exit(1);
        }
        close(p1[0]);

        char fd_buf[16];
        int num = p2[1];
        int idx = 0;
        char tmp[16];
        if (num == 0) {
            tmp[idx++] = '0';
        } else {
            while (num > 0 && idx < 15) {
                tmp[idx++] = (char)('0' + (num % 10));
                num /= 10;
            }
        }
        int out_i = 0;
        while (idx > 0) {
            fd_buf[out_i++] = tmp[--idx];
        }
        fd_buf[out_i] = '\0';

        execl("./child", "child", fname, fd_buf, (char *)NULL);

        const char msg[] = "execl error\n";
        write(p2[1], msg, sizeof(msg) - 1);
        close(p2[1]);
        exit(1);
    }

    close(p1[0]);
    close(p2[1]);

    char line[1024];
    int n = 0;
    char ans[1024];

    for (;;) {
        ssize_t rd = read(STDIN_FILENO, &ch, 1);
        if (rd < 0) {
            const char msg[] = "read stdin error\n";
            write(STDERR_FILENO, msg, sizeof(msg) - 1);
            break;
        }
        if (rd == 0) {
            break;
        }

        if (n < (int)sizeof(line) - 1) {
            line[n] = ch;
            n++;
        }

        if (ch == '\n') {
            if (write(p1[1], line, n) < 0) {
                const char msg[] = "write pipe1 error\n";
                write(STDERR_FILENO, msg, sizeof(msg) - 1);
                break;
            }

            ssize_t er = read(p2[0], ans, sizeof(ans));
            if (er < 0) {
                const char msg[] = "read pipe2 error\n";
                write(STDERR_FILENO, msg, sizeof(msg) - 1);
                break;
            }
            if (er == 0) {
                break;
            }
            if (!(er == 3 && ans[0] == 'O' && ans[1] == 'K' && ans[2] == '\n')) {
                write(STDOUT_FILENO, ans, er);
            }
            n = 0;
        }
    }

    close(p1[1]);
    close(p2[0]);

    int st = 0;
    if (waitpid(pid, &st, 0) < 0) {
        const char msg[] = "waitpid error\n";
        write(STDERR_FILENO, msg, sizeof(msg) - 1);
        exit(1);
    }

    exit(0);
}

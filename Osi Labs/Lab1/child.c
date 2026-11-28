#include <unistd.h>
#include <stdlib.h>
#include <fcntl.h>

int main(int argc, char *argv[]) {
    if (argc < 3) {
        const char msg[] = "bad args\n";
        write(STDERR_FILENO, msg, sizeof(msg) - 1);
        exit(1);
    }

    int p2_w = atoi(argv[2]);
    int out_f = open(argv[1], O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (out_f < 0) {
        const char msg[] = "open file error\n";
        write(p2_w, msg, sizeof(msg) - 1);
        close(p2_w);
        exit(1);
    }

    if (dup2(out_f, STDOUT_FILENO) < 0) {
        const char msg[] = "dup2 error\n";
        write(p2_w, msg, sizeof(msg) - 1);
        close(out_f);
        close(p2_w);
        exit(1);
    }
    close(out_f);

    char s[1024];
    int n = 0;
    char ch;

    for (;;) {
        ssize_t rd = read(STDIN_FILENO, &ch, 1);
        if (rd < 0) {
            const char msg[] = "read pipe1 error\n";
            write(p2_w, msg, sizeof(msg) - 1);
            close(p2_w);
            exit(1);
        }
        if (rd == 0) {
            break;
        }

        if (ch == '\n') {
            if (n > 0 && s[0] >= 'A' && s[0] <= 'Z') {
                write(STDOUT_FILENO, s, n);
                write(STDOUT_FILENO, "\n", 1);
                write(p2_w, "OK\n", 3);
            } else {
                const char err[] = "error: must start with uppercase: ";
                write(p2_w, err, sizeof(err) - 1);
                write(p2_w, s, n);
                write(p2_w, "\n", 1);
            }
            n = 0;
        } else if (n < (int)sizeof(s) - 1) {
            s[n] = ch;
            n++;
        }
    }

    close(p2_w);
    exit(0);
}

#define _DEFAULT_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <signal.h>
#include <unistd.h>
#include <sys/wait.h>

#define MAX 64
#define LEN 512

typedef struct {
    char name[LEN], cmd[LEN], after[LEN];
} Job;

static Job jobs[MAX];
static int n, edge[MAX][MAX], degree[MAX], order[MAX];

static void error(const char *text) {
    fprintf(stderr, "Error: %s\n", text);
    exit(1);
}

static char *trim(char *s) {
    s += strspn(s, " \t\r\n");
    size_t len = strlen(s);
    while (len && strchr(" \t\r\n", s[len - 1]))
        s[--len] = '\0';
    return s;
}

static int find_job(const char *name) {
    for (int i = 0; i < n; i++)
        if (!strcmp(jobs[i].name, name))
            return i;
    return -1;
}

static void read_ini(const char *path) {
    FILE *file = fopen(path, "r");
    if (!file)
        error("cannot open INI file");
    char line[LEN];
    Job *job = NULL;
    while (fgets(line, sizeof line, file)) {
        if (!strchr(line, '\n') && !feof(file))
            error("line too long");
        char *s = trim(line);
        if (!*s || *s == ';' || *s == '#')
            continue;
        if (*s == '[') {
            char *end = strchr(s, ']');
            if (!end || end[1] || n == MAX)
                error("bad section or too many jobs");
            *end = '\0';
            char *name = trim(s + 1);
            if (!*name || strpbrk(name, "[,") || find_job(name) >= 0)
                error("invalid or duplicate job name");
            job = &jobs[n++];
            strcpy(job->name, name);
            continue;
        }
        char *value = strchr(s, '=');
        if (!job || !value)
            error("expected a section and key=value");
        *value++ = '\0';
        char *key = trim(s);
        value = trim(value);
        char *field = NULL;
        if (!strcmp(key, "cmd")) field = job->cmd;
        if (!strcmp(key, "after")) field = job->after;
        if (!field || *field || !*value)
            error("unknown, repeated or empty key");
        strcpy(field, value);
    }
    if (ferror(file))
        error("INI read failed");
    fclose(file);
    if (!n)
        error("empty graph");
}

static void build_graph(void) {
    for (int i = 0; i < n; i++) {
        if (!jobs[i].cmd[0])
            error("missing cmd");
        if (!jobs[i].after[0])
            continue;
        char *list = jobs[i].after;
        while (list) {
            char *name = trim(strsep(&list, ","));
            int j = find_job(name);
            if (j < 0 || edge[j][i])
                error("unknown or repeated dependency");
            edge[j][i] = 1;
            degree[i]++;
        }
    }
}

static void check_graph(void) {
    int starts = 0, ends = 0;
    for (int i = 0; i < n; i++) {
        int out = 0;
        for (int j = 0; j < n; j++)
            out += edge[i][j];
        if (!degree[i]) starts++;
        if (!out) ends++;
    }
    if (!starts || !ends)
        error("no start or finish (cycle)");

    int seen[MAX] = {1};
    for (int pass = 0; pass < n; pass++)
        for (int i = 0; i < n; i++)
            for (int j = 0; j < n; j++)
                if (seen[i] && (edge[i][j] || edge[j][i]))
                    seen[j] = 1;
    for (int i = 0; i < n; i++)
        if (!seen[i]) error("disconnected graph");

    for (int step = 0; step < n; step++) {
        int i = 0;
        while (i < n && degree[i] != 0)
            i++;
        if (i == n)
            error("cycle in graph");
        order[step] = i;
        degree[i] = -1;
        for (int j = 0; j < n; j++)
            degree[j] -= edge[i][j];
    }
}

static void run_job(Job *job) {
    printf("START %s\n", job->name);
    pid_t pid = fork();
    if (pid < 0)
        error("fork failed");
    if (pid == 0) {
        if (setpgid(0, 0) < 0)
            _exit(126);
        execl("/bin/sh", "sh", "-c", job->cmd, (char *)NULL);
        _exit(127);
    }
    int status;
    while (waitpid(pid, &status, 0) < 0) {
        if (errno != EINTR)
            error("waitpid failed");
    }
    if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
        kill(-pid, SIGKILL);
        fprintf(stderr, "FAIL %s\n", job->name);
        exit(1);
    }
    printf("DONE %s\n", job->name);
}

int main(int argc, char **argv) {
    if (argc != 2)
        error("usage: ./dag file.ini");
    setbuf(stdout, NULL);
    read_ini(argv[1]);
    build_graph();
    check_graph();
    for (int i = 0; i < n; i++)
        run_job(&jobs[order[i]]);
    puts("DAG completed");
    return 0;
}

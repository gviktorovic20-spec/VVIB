#include "contract.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <limits.h>
#include <errno.h>
#include <dlfcn.h>

#define MAX_N 256
#define SPACE " \t\r\n"

static int read_int(int *value) {
    char *s = strtok(NULL, SPACE), *end;
    if (!s)
        return 0;
    errno = 0;
    long x = strtol(s, &end, 10);
    if (*end || errno || x < INT_MIN || x > INT_MAX)
        return 0;
    *value = (int)x;
    return 1;
}

static float read_float(void) {
    char *s = strtok(NULL, SPACE), *end;
    if (!s)
        return NAN;
    float x = strtof(s, &end);
    return *end ? NAN : x;
}

static void *library;
static Derivative derivative;
static Sorter sorter;

static int load_library(int number) {
    const char *path = number == 1 ? "./lib1.so" : "./lib2.so";
    void *next = dlopen(path, RTLD_NOW);
    if (!next) {
        fprintf(stderr, "%s\n", dlerror());
        return 0;
    }
    Derivative d = (Derivative)dlsym(next, "cos_derivative");
    Sorter s = (Sorter)dlsym(next, "sort");
    if (!d || !s) {
        fprintf(stderr, "Missing function in %s\n", path);
        dlclose(next);
        return 0;
    }
    if (library)
        dlclose(library);
    library = next;
    derivative = d;
    sorter = s;
    return 1;
}

int main(void) {
    int number = 1;
    if (!load_library(number))
        return 1;
    char line[4096];
    int array[MAX_N], n;
    while (fgets(line, sizeof line, stdin)) {
        if (!strchr(line, '\n') && !feof(stdin)) {
            int c;
            while ((c = getchar()) != '\n' && c != EOF) {}
            puts("Line too long");
            continue;
        }
        char *cmd = strtok(line, SPACE);
        if (!cmd)
            continue;
        if (strcmp(cmd, "0") == 0 && !strtok(NULL, SPACE)) {
            int next = number == 1 ? 2 : 1;
            if (load_library(next)) {
                number = next;
                printf("Library %d\n", number);
            }
            continue;
        }
        if (strcmp(cmd, "1") == 0) {
            float a = read_float();
            float dx = read_float();
            if (isfinite(a) && isfinite(dx) && dx != 0 && !strtok(NULL, SPACE)) {
                printf("%.6f\n", derivative(a, dx));
                continue;
            }
        } else if (strcmp(cmd, "2") == 0 && read_int(&n) && n >= 0 && n <= MAX_N) {
            int i = 0;
            while (i < n && read_int(&array[i]))
                i++;
            if (i == n && !strtok(NULL, SPACE)) {
                int *result = sorter(array, n);
                for (i = 0; i < n; i++)
                    printf("%s%d", i ? " " : "", result[i]);
                putchar('\n');
                continue;
            }
        }
        puts("Invalid command or arguments");
    }
    dlclose(library);
    return 0;
}

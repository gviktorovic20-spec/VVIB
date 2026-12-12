#define MAX_THREADS 4096
#define _POSIX_C_SOURCE 200809L
#include <pthread.h>
#include <time.h>
#include <fnmatch.h>
#include <unistd.h>

#define MAX_ROUNDS 1000000000000ULL
typedef unsigned long long U64;

typedef struct {
    U64 first;
    U64 end;
    U64 hits;
} Job;
static int observe;
static Job jobs[MAX_THREADS];
static pthread_t threads[MAX_THREADS];

static void output(const char *text) {
    unsigned length = 0;
    while (text[length] != '\0') {
        ++length;
    }
    write(STDOUT_FILENO, text, length);
}

static void print_number(const char *label, U64 value, int decimals) {
    char buffer[22];
    int i = 21;
    buffer[i] = '\0';
    for (int digit = 0; value > 0 || digit <= decimals; ++digit) {
        if (decimals > 0 && digit == decimals) {
            buffer[--i] = '.';
        }
        buffer[--i] = (char)('0' + value % 10);
        value /= 10;
    }
    output(label);
    output(buffer + i);
    output("\n");
}

static int parse_uint(const char *text, U64 limit, U64 *result) {
    U64 value = 0;
    if (*text == '\0') {
        return 0;
    }
    while (*text >= '0' && *text <= '9') {
        unsigned digit = (unsigned)(*text - '0');
        if (value > limit / 10 || (value == limit / 10 && digit > limit % 10)) {
            return 0;
        }
        value = value * 10 + digit;
        ++text;
    }
    if (*text != '\0') {
        return 0;
    }
    *result = value;
    return 1;
}

static U64 next_random(U64 *state) {
    *state += 0x9E3779B97F4A7C15ULL;
    U64 bits = *state;
    bits = (bits ^ (bits >> 30)) * 0xBF58476D1CE4E5B9ULL;
    bits = (bits ^ (bits >> 27)) * 0x94D049BB133111EBULL;
    return bits ^ (bits >> 31);
}

static unsigned random_index(U64 *state, U64 bound) {
    U64 threshold = (0ULL - bound) % bound;
    U64 value;
    do {
        value = next_random(state);
    } while (value < threshold);
    return (unsigned)(value % bound);
}

static U64 count_hits(U64 first, U64 end) {
    U64 hits = 0;
    for (U64 round = first; round < end; ++round) {
        U64 state = round;
        unsigned top = random_index(&state, 52);
        unsigned next = random_index(&state, 51);
        if (next >= top) {
            ++next;
        }
        if (top / 4 == next / 4) {
            ++hits;
        }
    }
    return hits;
}

static void *worker(void *argument) {
    Job *job = argument;
    if (observe) {
        struct timespec delay = {8, 0};
        nanosleep(&delay, 0);
    }
    job->hits = count_hits(job->first, job->end);
    return 0;
}

static int run_parallel(U64 rounds, unsigned workers, U64 *hits) {
    U64 chunk = rounds / workers;
    U64 extra = rounds % workers;
    U64 first = 0;
    unsigned started = 0;
    for (unsigned i = 0; i < workers; ++i) {
        U64 end = first + chunk + (i < extra);
        jobs[i] = (Job){first, end, 0};
        if (pthread_create(&threads[i], 0, worker, &jobs[i]) != 0) {
            break;
        }
        ++started;
        first = end;
    }
    int ok = started == workers;
    *hits = 0;
    for (unsigned i = 0; i < started; ++i) {
        if (pthread_join(threads[i], 0) == 0) {
            *hits += jobs[i].hits;
        } else {
            ok = 0;
        }
    }
    return ok;
}

static double monotonic_seconds(void) {
    struct timespec now;
    if (clock_gettime(CLOCK_MONOTONIC, &now) != 0) {
        return -1.0;
    }
    return (double)now.tv_sec + (double)now.tv_nsec / 1000000000.0;
}

static int usage(void) {
    output("Usage: monte_carlo --rounds N [--threads P] [--observe]\n");
    output("N: 1..1000000000000, P: 1..4096. Omit --threads for sequential mode.\n");
    return 2;
}

int main(int argc, char **argv) {
    U64 rounds = 0, workers = 0;
    for (int i = 1; i < argc; ++i) {
        if (fnmatch("--observe", argv[i], 0) == 0) {
            observe = 1;
        } else if (fnmatch("--rounds", argv[i], 0) == 0) {
            if (++i >= argc || !parse_uint(argv[i], MAX_ROUNDS, &rounds) || rounds == 0) {
                return usage();
            }
        } else if (fnmatch("--threads", argv[i], 0) == 0) {
            if (++i >= argc || !parse_uint(argv[i], MAX_THREADS, &workers) || workers == 0) {
                return usage();
            }
        } else {
            return usage();
        }
    }
    if (rounds == 0 || (observe && workers == 0)) {
        return usage();
    }

    U64 hits;
    double start = monotonic_seconds();
    if (workers == 0) {
        hits = count_hits(0, rounds);
    } else if (!run_parallel(rounds, (unsigned)workers, &hits)) {
        output("Thread start or wait failed.\n");
        return 1;
    }
    double end = monotonic_seconds();
    if (start < 0 || end < start) {
        output("Timer failed.\n");
        return 1;
    }

    print_number("rounds=", rounds, 0);
    print_number("workers=", workers, 0);
    print_number("hits=", hits, 0);
    print_number("probability=", (U64)(1000000.0 * (double)hits / (double)rounds + 0.5), 6);
    print_number("time_ms=", (U64)((end - start) * 1000000000.0 + 0.5), 6);
    return 0;
}

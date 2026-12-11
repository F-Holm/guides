#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "queue.h"

#define QUEUE_CAPACITY 8
#define BUF_SIZE 65536

/* --- wc mode ------------------------------------------------------------------ */

struct job {
    const char *path;
    size_t lines, words, bytes;
    int err; /* errno if the file could not be read, else 0 */
};

static atomic_size_t files_done;

static void count_file(struct job *job) {
    int fd = open(job->path, O_RDONLY);
    if (fd < 0) {
        job->err = errno;
        return;
    }
    static _Thread_local unsigned char buf[BUF_SIZE]; /* one buffer per thread */
    bool in_word = false;
    ssize_t n;
    while ((n = read(fd, buf, sizeof buf)) > 0) {
        job->bytes += (size_t)n;
        for (ssize_t i = 0; i < n; i++) {
            if (buf[i] == '\n') {
                job->lines++;
            }
            bool space = isspace(buf[i]);
            if (!space && !in_word) {
                job->words++;
            }
            in_word = !space;
        }
    }
    if (n < 0) {
        job->err = errno;
    }
    close(fd);
}

static void *worker(void *arg) {
    struct queue *q = arg;
    struct job *job;
    while ((job = queue_pop(q)) != NULL) {
        count_file(job); /* writes only to its own job: no lock needed */
        atomic_fetch_add(&files_done, 1);
    }
    return NULL;
}

static int digits(size_t v) {
    int d = 1;
    while (v >= 10) {
        v /= 10;
        d++;
    }
    return d;
}

static int run_wc(int nthreads, int nfiles, char **paths) {
    struct job *jobs = calloc((size_t)nfiles, sizeof *jobs);
    pthread_t *threads = calloc((size_t)nthreads, sizeof *threads);
    struct queue q;
    if (jobs == NULL || threads == NULL || queue_init(&q, QUEUE_CAPACITY) != 0) {
        fprintf(stderr, "pwc: out of memory\n");
        free(jobs);
        free(threads);
        return EXIT_FAILURE;
    }

    int started = 0;
    for (; started < nthreads; started++) {
        int rc = pthread_create(&threads[started], NULL, worker, &q);
        if (rc != 0) { /* pthread functions return the error, they do not set errno */
            fprintf(stderr, "pwc: pthread_create: %s\n", strerror(rc));
            break;
        }
    }

    for (int i = 0; i < nfiles && started > 0; i++) {
        jobs[i].path = paths[i];
        queue_push(&q, &jobs[i]); /* blocks when 8 jobs are pending: backpressure */
    }
    queue_close(&q);
    for (int i = 0; i < started; i++) {
        pthread_join(threads[i], NULL);
    }

    /* All workers are joined: reading the jobs now is safe without locks. */
    int status = started > 0 ? EXIT_SUCCESS : EXIT_FAILURE;
    size_t tl = 0, tw = 0, tb = 0;
    for (int i = 0; i < nfiles; i++) {
        if (jobs[i].err != 0) {
            char msg[256];
            strerror_r(jobs[i].err, msg, sizeof msg);
            fprintf(stderr, "pwc: %s: %s\n", jobs[i].path, msg);
            status = EXIT_FAILURE;
        }
        tl += jobs[i].lines;
        tw += jobs[i].words;
        tb += jobs[i].bytes;
    }
    int w = digits(tb); /* like GNU wc: width of the largest possible number */
    for (int i = 0; i < nfiles; i++) {
        if (jobs[i].err == 0) {
            printf("%*zu %*zu %*zu %s\n", w, jobs[i].lines, w, jobs[i].words, w, jobs[i].bytes,
                   jobs[i].path);
        }
    }
    if (nfiles > 1) {
        printf("%*zu %*zu %*zu total\n", w, tl, w, tw, w, tb);
    }

    if (started > 0 && atomic_load(&files_done) != (size_t)nfiles) {
        fprintf(stderr, "pwc: BUG: processed %zu of %d files\n", atomic_load(&files_done), nfiles);
        status = EXIT_FAILURE;
    }

    queue_destroy(&q);
    free(threads);
    free(jobs);
    return status;
}

/* --- race demo ------------------------------------------------------------------ */

#define DEMO_THREADS 4
#define DEMO_ITERS 1000000

/* DELIBERATE DATA RACE (undefined behavior), for demonstration only.
 * volatile forces a load and a store per increment, so updates get lost;
 * it does NOT make the increment atomic. ThreadSanitizer flags this. */
static volatile long plain_counter;
static atomic_long atomic_counter;
static long locked_counter;
static pthread_mutex_t counter_lock = PTHREAD_MUTEX_INITIALIZER;

static void *inc_plain(void *arg) {
    (void)arg;
    for (int i = 0; i < DEMO_ITERS; i++) {
        plain_counter++;
    }
    return NULL;
}

static void *inc_atomic(void *arg) {
    (void)arg;
    for (int i = 0; i < DEMO_ITERS; i++) {
        atomic_fetch_add(&atomic_counter, 1);
    }
    return NULL;
}

static void *inc_locked(void *arg) {
    (void)arg;
    for (int i = 0; i < DEMO_ITERS; i++) {
        pthread_mutex_lock(&counter_lock);
        locked_counter++;
        pthread_mutex_unlock(&counter_lock);
    }
    return NULL;
}

static double run_threads(void *(*fn)(void *)) {
    struct timespec t0, t1;
    clock_gettime(CLOCK_MONOTONIC, &t0);
    pthread_t t[DEMO_THREADS];
    for (int i = 0; i < DEMO_THREADS; i++) {
        pthread_create(&t[i], NULL, fn, NULL);
    }
    for (int i = 0; i < DEMO_THREADS; i++) {
        pthread_join(t[i], NULL);
    }
    clock_gettime(CLOCK_MONOTONIC, &t1);
    return (double)(t1.tv_sec - t0.tv_sec) * 1e3 + (double)(t1.tv_nsec - t0.tv_nsec) / 1e6;
}

static int run_race_demo(void) {
    long expected = (long)DEMO_THREADS * DEMO_ITERS;
    double ms = run_threads(inc_plain);
    printf("plain (racy):  %-10ld (expected %ld)  %.0f ms\n", plain_counter, expected, ms);
    ms = run_threads(inc_atomic);
    printf("atomic:        %-10ld                      %.0f ms\n", atomic_load(&atomic_counter), ms);
    ms = run_threads(inc_locked);
    printf("mutex:         %-10ld                      %.0f ms\n", locked_counter, ms);
    return EXIT_SUCCESS;
}

/* --- main ----------------------------------------------------------------------- */

int main(int argc, char *argv[]) {
    if (argc == 2 && strcmp(argv[1], "race-demo") == 0) {
        return run_race_demo();
    }

    int nthreads = 4;
    int first = 1;
    if (argc > 2 && strcmp(argv[1], "-j") == 0) {
        nthreads = atoi(argv[2]);
        first = 3;
    }
    if (nthreads < 1 || nthreads > 256 || first >= argc) {
        fprintf(stderr, "usage: pwc [-j N] <file>...\n       pwc race-demo\n");
        return EXIT_FAILURE;
    }
    return run_wc(nthreads, argc - first, argv + first);
}

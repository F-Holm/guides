/* Bug class: data race.                       Tool: ThreadSanitizer (also helgrind)
 * Four threads each count to 1,000,000:  ./counter  ->  total 4000000 (often less) */
#include <pthread.h>
#include <stdio.h>

#define THREADS 4
#define PER_THREAD 1000000

static long total;

static void *work(void *arg) {
    (void)arg;
    for (int i = 0; i < PER_THREAD; i++) {
        total++;
    }
    return NULL;
}

int main(void) {
    pthread_t t[THREADS];
    for (int i = 0; i < THREADS; i++) {
        pthread_create(&t[i], NULL, work, NULL);
    }
    for (int i = 0; i < THREADS; i++) {
        pthread_join(t[i], NULL);
    }
    printf("total %ld (expected %d)\n", total, THREADS * PER_THREAD);
    return 0;
}

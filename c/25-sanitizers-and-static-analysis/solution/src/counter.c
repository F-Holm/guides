/* Fixed: `total++` from several threads is a read-modify-write race. Each
 * thread now counts in a local variable and adds its result once, atomically.
 * (A mutex around total++ would also be correct, but a million lock/unlock
 * pairs per thread are slow.) */
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>

#define THREADS 4
#define PER_THREAD 1000000

static atomic_long total;

static void *work(void *arg) {
    (void)arg;
    long local = 0;
    for (int i = 0; i < PER_THREAD; i++) {
        local++;
    }
    atomic_fetch_add(&total, local);
    return NULL;
}

int main(void) {
    pthread_t t[THREADS];
    for (int i = 0; i < THREADS; i++) {
        if (pthread_create(&t[i], NULL, work, NULL) != 0) {
            fprintf(stderr, "counter: pthread_create failed\n");
            return 1;
        }
    }
    for (int i = 0; i < THREADS; i++) {
        pthread_join(t[i], NULL);
    }
    printf("total %ld (expected %d)\n", atomic_load(&total), THREADS * PER_THREAD);
    return 0;
}

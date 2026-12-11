/* Fixed bug 4: each thread locked "from" then "to", so two opposite transfers
 * each held one lock and waited forever for the other (lock-order inversion).
 * Every thread now takes the two locks in the same global order. */
#include <pthread.h>
#include <stdio.h>
#include <time.h>

struct account {
    int id; /* defines the lock order */
    pthread_mutex_t lock;
    long balance;
};

struct transfer {
    struct account *from;
    struct account *to;
    long amount;
};

static void pause_ms(long ms) {
    struct timespec ts = {.tv_sec = ms / 1000, .tv_nsec = (ms % 1000) * 1000000L};
    nanosleep(&ts, NULL);
}

static void *do_transfer(void *arg) {
    struct transfer *t = arg;
    /* Lock order: lower account id first, whatever the transfer direction. */
    struct account *first = t->from->id < t->to->id ? t->from : t->to;
    struct account *second = first == t->from ? t->to : t->from;
    pthread_mutex_lock(&first->lock);
    pause_ms(100); /* "some work"; no longer a problem */
    pthread_mutex_lock(&second->lock);
    t->from->balance -= t->amount;
    t->to->balance += t->amount;
    pthread_mutex_unlock(&second->lock);
    pthread_mutex_unlock(&first->lock);
    return NULL;
}

int main(void) {
    struct account alice = {1, PTHREAD_MUTEX_INITIALIZER, 100};
    struct account bob = {2, PTHREAD_MUTEX_INITIALIZER, 100};
    struct transfer t1 = {&alice, &bob, 30};
    struct transfer t2 = {&bob, &alice, 20};

    pthread_t a, b;
    pthread_create(&a, NULL, do_transfer, &t1);
    pthread_create(&b, NULL, do_transfer, &t2);
    pthread_join(a, NULL);
    pthread_join(b, NULL);
    printf("alice %ld, bob %ld\n", alice.balance, bob.balance);
    return 0;
}

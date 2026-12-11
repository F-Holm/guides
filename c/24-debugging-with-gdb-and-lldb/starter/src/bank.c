/* Bug 4 (hang): two threads transfer money between two accounts.
 *   ./bank        prints its PID, then never finishes   */
#include <pthread.h>
#include <stdio.h>
#include <time.h>
#include <unistd.h>
#ifdef __linux__
#include <sys/prctl.h>
#endif

struct account {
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
    pthread_mutex_lock(&t->from->lock);
    pause_ms(100); /* "some work"; makes the bug happen every time */
    pthread_mutex_lock(&t->to->lock);
    t->from->balance -= t->amount;
    t->to->balance += t->amount;
    pthread_mutex_unlock(&t->to->lock);
    pthread_mutex_unlock(&t->from->lock);
    return NULL;
}

int main(void) {
#if defined(__linux__) && defined(PR_SET_PTRACER)
    /* Lets any debugger of this user attach (gdb -p / lldb -p) even when
     * /proc/sys/kernel/yama/ptrace_scope is 1. For this exercise only. */
    prctl(PR_SET_PTRACER, PR_SET_PTRACER_ANY, 0, 0, 0);
#endif
    struct account alice = {PTHREAD_MUTEX_INITIALIZER, 100};
    struct account bob = {PTHREAD_MUTEX_INITIALIZER, 100};
    struct transfer t1 = {&alice, &bob, 30};
    struct transfer t2 = {&bob, &alice, 20};

    printf("bank: pid %d\n", (int)getpid());
    fflush(stdout);

    pthread_t a, b;
    pthread_create(&a, NULL, do_transfer, &t1);
    pthread_create(&b, NULL, do_transfer, &t2);
    pthread_join(a, NULL);
    pthread_join(b, NULL);
    printf("alice %ld, bob %ld\n", alice.balance, bob.balance);
    return 0;
}

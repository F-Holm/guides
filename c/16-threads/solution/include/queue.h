#ifndef QUEUE_H
#define QUEUE_H

#include <pthread.h>
#include <stdbool.h>
#include <stddef.h>

/* A bounded, blocking, multi-producer/multi-consumer queue of pointers. */
struct queue {
    void **items; /* ring buffer */
    size_t capacity;
    size_t head; /* next item to pop */
    size_t count;
    bool closed;
    pthread_mutex_t lock;
    pthread_cond_t not_empty;
    pthread_cond_t not_full;
};

int queue_init(struct queue *q, size_t capacity); /* 0 or -1 */
void queue_destroy(struct queue *q);

/* Blocks while full. Returns 0, or -1 if the queue is closed. */
int queue_push(struct queue *q, void *item);

/* Blocks while empty. Returns NULL once the queue is closed and drained. */
void *queue_pop(struct queue *q);

/* No more pushes; wakes every waiting thread. */
void queue_close(struct queue *q);

#endif /* QUEUE_H */

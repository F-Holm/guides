#include "queue.h"

#include <stdlib.h>

int queue_init(struct queue *q, size_t capacity) {
    q->items = malloc(capacity * sizeof *q->items);
    if (q->items == NULL) {
        return -1;
    }
    q->capacity = capacity;
    q->head = 0;
    q->count = 0;
    q->closed = false;
    pthread_mutex_init(&q->lock, NULL);
    pthread_cond_init(&q->not_empty, NULL);
    pthread_cond_init(&q->not_full, NULL);
    return 0;
}

void queue_destroy(struct queue *q) {
    pthread_cond_destroy(&q->not_full);
    pthread_cond_destroy(&q->not_empty);
    pthread_mutex_destroy(&q->lock);
    free(q->items);
}

int queue_push(struct queue *q, void *item) {
    pthread_mutex_lock(&q->lock);
    while (q->count == q->capacity && !q->closed) { /* while: re-check after every wakeup */
        pthread_cond_wait(&q->not_full, &q->lock);
    }
    if (q->closed) {
        pthread_mutex_unlock(&q->lock);
        return -1;
    }
    q->items[(q->head + q->count) % q->capacity] = item;
    q->count++;
    pthread_cond_signal(&q->not_empty); /* one new item: wake one consumer */
    pthread_mutex_unlock(&q->lock);
    return 0;
}

void *queue_pop(struct queue *q) {
    pthread_mutex_lock(&q->lock);
    while (q->count == 0 && !q->closed) {
        pthread_cond_wait(&q->not_empty, &q->lock);
    }
    void *item = NULL;
    if (q->count > 0) { /* closed queues are still drained */
        item = q->items[q->head];
        q->head = (q->head + 1) % q->capacity;
        q->count--;
        pthread_cond_signal(&q->not_full);
    }
    pthread_mutex_unlock(&q->lock);
    return item;
}

void queue_close(struct queue *q) {
    pthread_mutex_lock(&q->lock);
    q->closed = true;
    pthread_cond_broadcast(&q->not_empty); /* everybody must see the state change */
    pthread_cond_broadcast(&q->not_full);
    pthread_mutex_unlock(&q->lock);
}

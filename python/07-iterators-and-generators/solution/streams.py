"""Iterators and generators: data that is produced when somebody asks for it."""

import heapq
from collections import deque
from itertools import count, islice


class Countdown:
    """An object that can be gone through many times: each `for` gets a new iterator."""

    def __init__(self, start):
        self.start = start

    def __iter__(self):
        return CountdownIterator(self.start)

    def __reversed__(self):
        return iter(range(1, self.start + 1))


class CountdownIterator:
    """The iterator by hand: it remembers where it is, and it is used only once."""

    def __init__(self, current):
        self.current = current

    def __iter__(self):
        return self

    def __next__(self):
        if self.current <= 0:
            raise StopIteration
        self.current -= 1
        return self.current + 1


def primes():
    """Produce all the prime numbers. There is no end."""
    yield 2
    yield 3
    found = [3]
    for n in count(5, 2):
        for prime in found:
            if n % prime == 0:
                break
            if prime * prime > n:  # there cannot be a divisor beyond the square root
                found.append(n)
                yield n
                break


def chunks(iterable, size):
    """Produce tuples of `size` items. The last one can be shorter."""
    iterator = iter(iterable)  # the same one for all the turns
    while chunk := tuple(islice(iterator, size)):
        yield chunk


def windows(iterable, size):
    """Produce each group of `size` items in a row: (1, 2), (2, 3), (3, 4)..."""
    window = deque(maxlen=size)  # when it is full, adding one drops the oldest
    for item in iterable:
        window.append(item)
        if len(window) == size:
            yield tuple(window)


def flatten(items):
    """Produce the items of lists inside lists, at any depth."""
    for item in items:
        if isinstance(item, list | tuple):
            yield from flatten(item)
        else:
            yield item


def merge(*iterables):
    """Join iterables which are already sorted, in order, without loading them."""
    # In the heap there is only the next item of each one. The number breaks the ties, so
    # the iterators are never compared.
    heap = []
    for number, iterator in enumerate(map(iter, iterables)):
        for item in iterator:
            heap.append((item, number, iterator))
            break
    heapq.heapify(heap)
    while heap:
        item, number, iterator = heap[0]
        yield item
        try:
            heapq.heapreplace(heap, (next(iterator), number, iterator))
        except StopIteration:
            heapq.heappop(heap)


def average():
    """Receive numbers with send(), and answer each time with the average until now."""
    total, value = 0, None
    for times in count(1):
        total += yield value
        value = total / times

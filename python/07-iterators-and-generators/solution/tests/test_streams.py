import subprocess
import sys
from itertools import count, islice

import pytest
from streams import Countdown, average, chunks, flatten, merge, primes, windows


def test_countdown():
    countdown = Countdown(3)
    assert list(countdown) == [3, 2, 1]
    assert list(countdown) == [3, 2, 1]  # again
    assert [(a, b) for a in countdown for b in countdown][:4] == [
        (3, 3),
        (3, 2),
        (3, 1),
        (2, 3),
    ]
    assert list(reversed(countdown)) == [1, 2, 3]
    assert list(Countdown(0)) == []


def test_countdown_iterator():
    iterator = iter(Countdown(1))
    assert iter(iterator) is iterator
    assert next(iterator) == 1
    for _ in range(2):
        with pytest.raises(StopIteration):
            next(iterator)


def test_primes():
    assert list(islice(primes(), 12)) == [2, 3, 5, 7, 11, 13, 17, 19, 23, 29, 31, 37]
    assert next(islice(primes(), 9999, None)) == 104729


def test_chunks():
    assert list(chunks("abcde", 2)) == [("a", "b"), ("c", "d"), ("e",)]
    assert list(chunks([], 2)) == []
    assert next(chunks(count(), 3)) == (0, 1, 2)
    assert list(chunks(iter([0, 0, 0]), 1)) == [(0,), (0,), (0,)]


def test_windows():
    assert list(windows([1, 2, 3, 4], 2)) == [(1, 2), (2, 3), (3, 4)]
    assert list(windows([1], 2)) == []
    assert next(windows(count(), 3)) == (0, 1, 2)


def test_flatten():
    assert list(flatten([1, [2, (3, [])], [[[4]]], "ab"])) == [1, 2, 3, 4, "ab"]


def test_merge():
    assert list(merge([1, 4, 9], [], (2, 4), iter([3]))) == [1, 2, 3, 4, 4, 9]
    assert list(merge()) == []
    assert list(islice(merge(count(0, 2), count(1, 2)), 5)) == [0, 1, 2, 3, 4]


def test_merge_does_not_read_ahead():
    read = []

    def noisy(items):
        for item in items:
            read.append(item)
            yield item

    merged = merge(noisy([1, 5, 6]), noisy([2, 3]))
    assert read == []
    assert next(merged) == 1
    assert read == [1, 2]


def test_average():
    generator = average()
    next(generator)
    assert [generator.send(n) for n in (10, 20, 60)] == [10, 15, 30]


LOG = """\
2030-01-31T10:00:00 INFO web started
2030-01-31T10:00:01 ERROR db no disk
Traceback (most recent call last):
2030-01-31T10:00:02 ERROR web no db
2030-01-31T10:00:03 ERROR web no db
"""


def test_logs(tmp_path):
    (tmp_path / "1.log").write_text(LOG)
    (tmp_path / "2.log").write_text("2030-02-01T00:00:00 ERROR cache x")
    files = [str(tmp_path / "1.log"), str(tmp_path / "2.log")]

    def run(*arguments, **options):
        command = [sys.executable, "logs.py", *arguments]
        return subprocess.run(
            command, capture_output=True, text=True, check=True, **options
        ).stdout

    assert run(*files) == "     2 web\n     1 cache\n     1 db\n"
    assert run(input=LOG) == "     2 web\n     1 db\n"


def test_logs_memory():
    """A log of 100 MB, in a process that cannot have so much memory."""
    code = """
import resource, sys
import logs
resource.setrlimit(resource.RLIMIT_AS, (100_000_000, 100_000_000))
line = "2030-01-31T10:00:00 ERROR web " + "x" * 1000
errors = logs.only("ERROR", logs.parse(line for _ in range(100_000)))
print(sum(1 for _ in errors))
"""
    result = subprocess.run(
        [sys.executable, "-c", code], capture_output=True, text=True, check=False
    )
    assert result.stdout == "100000\n", result.stderr

"""Summarizes a log, however large it is, with a pipeline of generators.

Each line is: 2030-01-31T10:00:00 LEVEL SERVICE text of the message
"""

import sys
from collections import Counter
from typing import NamedTuple


class Entry(NamedTuple):
    time: str
    level: str
    service: str
    message: str


def read_lines(paths):
    """Produce the lines of the files, one after another. Without files, stdin."""
    if not paths:
        yield from sys.stdin
    for path in paths:
        with open(path, encoding="utf-8", errors="replace") as file:
            yield from file


def parse(lines):
    """Produce an Entry for each line. Those that are not valid are skipped."""
    for line in lines:
        parts = line.rstrip("\n").split(" ", 3)
        if len(parts) == 4 and parts[1].isupper():
            yield Entry(*parts)


def only(level, entries):
    return (entry for entry in entries if entry.level == level)


def main(arguments):
    errors = only("ERROR", parse(read_lines(arguments)))
    counts = Counter(entry.service for entry in errors)  # here, the data starts to move
    for service, times in sorted(counts.items(), key=lambda pair: (-pair[1], pair[0])):
        print(f"{times:6} {service}")


if __name__ == "__main__":
    main(sys.argv[1:])

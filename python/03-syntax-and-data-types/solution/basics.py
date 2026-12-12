"""Small functions with the basic types."""

import re
from collections import Counter
from decimal import ROUND_DOWN, Decimal

ROMAN = {
    **{"M": 1000, "CM": 900, "D": 500, "CD": 400, "C": 100, "XC": 90},
    **{"L": 50, "XL": 40, "X": 10, "IX": 9, "V": 5, "IV": 4, "I": 1},
}


def roman(number):
    """Return the number, from 1 to 3999, in Roman numerals."""
    result = ""
    for symbol, value in ROMAN.items():  # a dict keeps the order
        times, number = divmod(number, value)
        result += symbol * times
    return result


def top_words(text, count):
    """Return the most frequent words, as pairs (word, times). Ties go by alphabet."""
    words = Counter(re.findall(r"[^\W\d_]+(?:'[^\W\d_]+)*", text.casefold()))
    # The tuple (-times, word) sorts by the first, and then by the second.
    return sorted(words.items(), key=lambda pair: (-pair[1], pair[0]))[:count]


def split_bill(total, people):
    """Split an amount, such as "10.00", in parts that add up exactly to it."""
    cent = Decimal("0.01")
    total = Decimal(total)
    share = (total / people).quantize(cent, rounding=ROUND_DOWN)
    left = int((total - share * people) / cent)
    return [share + cent if i < left else share for i in range(people)]


def invert(mapping):
    """Return a dict from each value to the sorted list of its keys."""
    result = {}
    for key, value in mapping.items():
        result.setdefault(value, []).append(key)
    return {value: sorted(keys) for value, keys in result.items()}


def transpose(rows):
    """Swap the rows and the columns. All the rows must have the same length."""
    return [list(column) for column in zip(*rows, strict=True)]


def without_duplicates(items):
    """Return the items, which can be lists, without repetitions, in the same order."""
    result, seen = [], set()
    for item in items:
        # A list cannot be in a set. A tuple can.
        key = tuple(item) if isinstance(item, list) else item
        if key not in seen:
            seen.add(key)
            result.append(item)
    return result


def table(rows):
    """Return the rows as text: numbers to the right, and the rest to the left."""
    if not rows:
        return ""
    cells = [[str(cell) for cell in row] for row in rows]
    widths = [max(len(cell) for cell in column) for column in transpose(cells)]
    lines = []
    for row, texts in zip(rows, cells, strict=True):
        parts = [
            f"{text:>{width}}"
            if isinstance(value, int | float | Decimal)
            else f"{text:<{width}}"
            for value, text, width in zip(row, texts, widths, strict=True)
        ]
        lines.append("  ".join(parts).rstrip())
    return "\n".join(lines)

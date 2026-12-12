from decimal import Decimal

import pytest
from basics import (
    invert,
    roman,
    split_bill,
    table,
    top_words,
    transpose,
    without_duplicates,
)


@pytest.mark.parametrize(
    ("number", "expected"),
    [(1, "I"), (4, "IV"), (9, "IX"), (14, "XIV"), (1994, "MCMXCIV"), (3999, "MMMCMXCIX")],
)
def test_roman(number, expected):
    assert roman(number) == expected


def test_top_words():
    text = "The cat, the dog; THE end. Dog's cat? Café 42"
    assert top_words(text, 3) == [("the", 3), ("cat", 2), ("café", 1)]
    assert top_words("b a b a c", 2) == [("a", 2), ("b", 2)]
    assert top_words("", 5) == []


@pytest.mark.parametrize(
    ("total", "people", "expected"),
    [
        ("10.00", 3, ["3.34", "3.33", "3.33"]),
        ("0.30", 3, ["0.10", "0.10", "0.10"]),
        ("0.02", 3, ["0.01", "0.01", "0.00"]),
        ("1234567890123456.78", 2, ["617283945061728.39", "617283945061728.39"]),
    ],
)
def test_split_bill(total, people, expected):
    parts = split_bill(total, people)
    assert parts == [Decimal(part) for part in expected]
    assert sum(parts) == Decimal(total)


def test_invert():
    assert invert({"b": 1, "a": 1, "c": 2}) == {1: ["a", "b"], 2: ["c"]}


def test_transpose():
    assert transpose([[1, 2, 3], [4, 5, 6]]) == [[1, 4], [2, 5], [3, 6]]
    assert transpose([]) == []
    with pytest.raises(ValueError):
        transpose([[1, 2], [3]])


def test_without_duplicates():
    assert without_duplicates([3, 1, 3, 2, 1]) == [3, 1, 2]
    assert without_duplicates([[1, 2], [1], [1, 2]]) == [[1, 2], [1]]


def test_table():
    assert table([["pen", 5], ["notebook", 12]]) == "pen        5\nnotebook  12"
    assert table([]) == ""

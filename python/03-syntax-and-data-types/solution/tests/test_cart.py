import subprocess
import sys

import pytest
from cart import execute


def run(*lines):
    cart = {}
    return [execute(cart, line) for line in lines]


def test_show():
    commands = ["add 3 pen 0.10", "add notebook 2.50", "add 2 pen 0.10", "", "show"]
    assert run(*commands)[-1] == "1  notebook  2.50\n5  pen       0.50\n   total     3.00"


def test_an_empty_cart():
    assert run("show") == ["  total  0"]


def test_remove():
    assert run("add pen 1", "remove pen", "rm pen") == ["", "", "there is no pen"]


@pytest.mark.parametrize(
    ("line", "expected"),
    [
        ("add pen x", "wrong price: x"),
        ("add pen -1", "wrong price: -1"),
        ("add pen NaN", "wrong price: NaN"),
        ("add", "wrong command: add"),
        ("add 0 pen 1", "wrong command: add"),
        ("fly away", "wrong command: fly"),
        ("show me", "wrong command: show"),
    ],
)
def test_mistakes(line, expected):
    assert run(line) == [expected]


def test_program():
    result = subprocess.run(
        [sys.executable, "cart.py"],
        input="add 3 pen 0.10\nshow\n",
        capture_output=True,
        text=True,
        check=True,
    )
    assert result.stdout == "3  pen    0.30\n   total  0.30\n"

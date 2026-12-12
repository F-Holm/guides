import pytest
from toolbox import compose, make_commands, make_counter, memoize, retry


def test_compose():
    assert compose(str.strip, str.upper, len)("  abc ") == 3
    assert compose()("same") == "same"


def test_counters_are_independent():
    a, b = make_counter(), make_counter(10, step=-5)
    assert [a(), a(), b(), a(), b()] == [0, 1, 10, 2, 5]


def test_memoize():
    calls = []

    @memoize
    def power(base, exponent=2, *, offset=0):
        """Docs."""
        calls.append((base, exponent, offset))
        return base**exponent + offset

    assert [power(3), power(3, 2), power(base=3), power(exponent=2, base=3)] == [9] * 4
    assert len(calls) == 1
    assert power(3, offset=1) == 10
    assert power(3, 3) == 27
    assert len(calls) == 3
    assert len(power.cache) == 3
    assert (power.__name__, power.__doc__) == ("power", "Docs.")


def test_memoize_makes_fibonacci_fast():
    @memoize
    def fibonacci(n):
        return n if n < 2 else fibonacci(n - 1) + fibonacci(n - 2)

    assert fibonacci(90) == 2880067194370816120


def test_memoize_remembers_none_and_not_errors():
    calls = []

    @memoize
    def function(n):
        calls.append(n)
        if n < 0:
            raise ValueError(n)

    function(1)
    function(1)
    for _ in range(2):
        with pytest.raises(ValueError):
            function(-1)
    assert calls == [1, -1, -1]


def flaky(failures, error=OSError):
    """Return a function that fails the first times."""
    attempts = []

    def function(value):
        """Docs."""
        attempts.append(value)
        if len(attempts) <= failures:
            raise error(f"failure {len(attempts)}")
        return value

    function.attempts = attempts
    return function


def test_retry():
    waits = []
    function = flaky(3)
    wrapped = retry(4, on=OSError, wait=0.5, sleep=waits.append)(function)
    assert wrapped(7) == 7
    assert function.attempts == [7] * 4
    assert waits == [0.5, 1.0, 2.0]
    assert wrapped.__doc__ == "Docs."


def test_retry_gives_up():
    waits = []
    with pytest.raises(OSError, match="failure 3"):
        retry(3, wait=1, sleep=waits.append)(flaky(9))(1)
    assert waits == [1, 2]


def test_retry_only_the_expected_errors():
    function = flaky(1, KeyError)
    with pytest.raises(KeyError):
        retry(5, on=(OSError, ValueError))(function)(1)
    assert len(function.attempts) == 1


def test_retry_without_parentheses():
    function = flaky(2)
    assert retry(function)(5) == 5


@pytest.fixture
def run():
    command, run = make_commands()

    @command
    def greet(name, greeting="Hello"):
        """Say hello."""
        return f"{greeting}, {name}"

    @command
    def add_all(*numbers):
        """Add numbers."""
        return str(sum(map(int, numbers)))

    assert greet("me") == "Hello, me"
    return run


def test_commands(run):
    assert run("greet Ana") == "Hello, Ana"
    assert run("greet Ana Hi") == "Hi, Ana"
    assert run("add-all 1 2 3") == "6"
    assert run("add-all") == "0"


def test_wrong_commands(run):
    assert run("sing") == "unknown command: sing"
    assert run("greet") == "greet: missing a required argument: 'name'"
    assert run("greet a b c") == "greet: too many positional arguments"


def test_help(run):
    assert run("help") == (
        "add-all(*numbers): Add numbers.\ngreet(name, greeting='Hello'): Say hello."
    )


def test_registries_are_independent(run):
    _, other = make_commands()
    assert other("greet Ana") == "unknown command: greet"

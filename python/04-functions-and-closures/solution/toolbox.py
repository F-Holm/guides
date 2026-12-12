"""Functions that receive and return functions."""

import functools
import inspect
import time


def compose(*functions):
    """Return a function that applies them from left to right."""

    def composed(value):
        for function in functions:
            value = function(value)
        return value

    return composed


def make_counter(start=0, *, step=1):
    """Return a function that returns the next number each time."""
    number = start - step

    def counter():
        nonlocal number  # without this, the assignment would create another variable
        number += step
        return number

    return counter


def memoize(function):
    """Remember the results. The arguments have to be hashable."""
    cache = {}

    @functools.wraps(function)
    def wrapper(*args, **kwargs):
        # f(1, b=2) and f(b=2, a=1) are the same call. The signature knows it.
        bound = signature.bind(*args, **kwargs)
        bound.apply_defaults()
        key = (bound.args, tuple(sorted(bound.kwargs.items())))
        if key not in cache:
            cache[key] = function(*args, **kwargs)
        return cache[key]

    signature = inspect.signature(function)
    wrapper.cache = cache
    return wrapper


def retry(times=3, *, on=Exception, wait=0.0, sleep=time.sleep):
    """Return a decorator: if the function fails with `on`, try again, `times` in total.

    It waits between attempts, and each time, twice as long. It can be used without
    parentheses: @retry
    """
    if callable(times):  # @retry: the first argument is the function
        return retry()(times)

    def decorator(function):
        @functools.wraps(function)
        def wrapper(*args, **kwargs):
            for attempt in range(1, times + 1):
                try:
                    return function(*args, **kwargs)
                except on:
                    if attempt == times:
                        raise
                    sleep(wait * 2 ** (attempt - 1))

        return wrapper

    return decorator


def make_commands():
    """Return two functions: a decorator that registers commands, and another to run them.

    The name of a command is the one of its function. Each parameter takes a word, *args
    takes the rest, and a parameter with a default value is optional.
    """
    commands = {}

    def command(function):
        commands[function.__name__.replace("_", "-")] = function
        return function  # unchanged, so it can also be called normally

    def run(line):
        name, *arguments = line.split()
        if name == "help":
            return "\n".join(
                f"{name}{inspect.signature(function)}: {function.__doc__}"
                for name, function in sorted(commands.items())
            )
        if name not in commands:
            return f"unknown command: {name}"
        try:
            inspect.signature(commands[name]).bind(*arguments)
        except TypeError as error:
            return f"{name}: {error}"
        return commands[name](*arguments)

    return command, run

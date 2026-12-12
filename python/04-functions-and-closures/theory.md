# 04 · Functions and closures

## Goals

- Use all the kinds of parameters.
- Avoid the trap of mutable default values.
- Write closures, and functions that receive functions.
- Write decorators, with and without arguments.

## Parameters

```console
>>> def f(a, b=2, *args, c, d=4, **kwargs): return a, b, args, c, d, kwargs
>>> f(1, c=3)
(1, 2, (), 3, 4, {})
>>> f(1, 5, 6, 7, c=3, z=9)
(1, 5, (6, 7), 3, 4, {'z': 9})
>>> f(1)
TypeError: f() missing 1 required keyword-only argument: 'c'
```

| | |
|---|---|
| `a`, `b=2` | by position or by name. `b` is optional |
| `*args` | the rest of the positional ones, in a tuple |
| after `*args`, or after a lonely `*` | only by name |
| before a `/` | only by position |
| `**kwargs` | the rest of those with a name, in a dict |

Ask for options by name. `search(text, True, False)` says nothing. With `def search(text, *, regex=False, case=False)`, the call has to say `search(text, regex=True)`.

When calling, the asterisks do the opposite: `f(*values, **options)` passes each item as an argument.

### Default values are created only once

When the function is **defined**, and not each time that it is called:

```console
>>> def add(item, items=[]):
...     items.append(item)
...     return items
>>> add(1)
[1]
>>> add(2)
[1, 2]
```

With something that can change, use `None`:

```py
def add(item, items=None):
    if items is None:
        items = []
```

## Functions are values

They can be stored, passed and returned. `sorted(words, key=len)` passes `len`, without parentheses. `lambda x: x * 2` is a function with only an expression, and no name.

```py
OPERATIONS = {"+": operator.add, "-": operator.sub}
OPERATIONS[symbol](a, b)
```

## Closures

A function defined inside another can use its variables, also after the other has ended:

```console
>>> def make_adder(n):
...     def add(x): return x + n
...     return add
>>> add5 = make_adder(5)
>>> add5(1)
6
```

Each call to `make_adder` creates another `n`. It is an object with only one method.

To **assign** a variable from outside, say so with `nonlocal`:

```console
>>> def outer():
...     total = 0
...     def inner():
...         total += 1
...     inner()
>>> outer()
UnboundLocalError: cannot access local variable 'total' where it is not associated with a value
```

A variable which is assigned anywhere in a function is local in the whole function. For those of the module, the word is `global`, and it is better to avoid it.

### It is the variable, and not its value

```console
>>> functions = [lambda: i for i in range(3)]
>>> [function() for function in functions]
[2, 2, 2]
```

The three use the same `i`, and look at it when they are called. The solution is to keep the value in a default argument, `lambda i=i: i`, or with `functools.partial`.

## Decorators

A decorator receives a function, and returns another that takes its place. `@log` above `def square` is the same as `square = log(square)`:

```console
>>> def log(function):
...     def wrapper(*args, **kwargs):
...         print("->", function.__name__, args, kwargs)
...         return function(*args, **kwargs)
...     return wrapper
>>> @log
... def square(x):
...     "Square."
...     return x * x
>>> square(3)
-> square (3,) {}
9
>>> square.__name__, square.__doc__
('wrapper', None)
```

The name and the documentation have been lost. `@functools.wraps(function)` above `wrapper` copies them. Always use it.

### With arguments

`@retry(times=3)` **calls** `retry`, and what it returns is the decorator. So there are three levels:

```py
def retry(times):
    def decorator(function):
        @functools.wraps(function)
        def wrapper(*args, **kwargs):
            ...
        return wrapper
    return decorator
```

### They do not have to wrap

Some only take note of the function, and return it unchanged. This is how `@app.get("/")` works in FastAPI, or `@pytest.fixture`:

```py
handlers = {}

def handler(function):
    handlers[function.__name__] = function
    return function
```

## In the standard library

- `functools.cache` and `lru_cache(maxsize=100)`: remember the results.
- `functools.partial(int, base=2)`: a function with some arguments already given.
- `inspect.signature(f)`: the parameters of a function. `.bind(...)` checks if some arguments fit.

## Debugging tips

- `f.__defaults__`, `f.__closure__[0].cell_contents` and `f.__wrapped__` (which `wraps` leaves) show what is inside.
- In a traceback, many lines called `wrapper` are decorators without `wraps`.

## Common pitfalls

- `key=f()` instead of `key=f`.
- A function without `return` returns `None`. A `wrapper` that forgets it loses the result.
- `def f(now=time.time())`: always the time when the program started.

## Further reading

- [docs.python.org/3/tutorial/controlflow.html](https://docs.python.org/3/tutorial/controlflow.html#more-on-defining-functions)
- [docs.python.org/3/library/functools.html](https://docs.python.org/3/library/functools.html)

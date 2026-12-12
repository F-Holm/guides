# 05 · Classes and dataclasses

## Goals

- Write classes with state, properties and inheritance.
- Use dataclasses for data, and enums for fixed sets of values.
- Make your objects work with `+`, `==`, `len` and `for`.
- Distinguish a value from an entity.

## A class

```py
class Account:
    """A bank account."""

    def __init__(self, owner):
        self.owner = owner          # each object has its own
        self._movements = []

    def deposit(self, amount):
        self._movements.append(amount)

    @property
    def balance(self):              # account.balance, without parentheses
        return sum(self._movements)
```

`self` is the object, and it is always written. There is no `private`: a `_` at the start means "do not touch this from outside". Start with normal attributes, and not with `get_x()`: if one day you need code, a `@property` keeps the same use.

A variable in the body of the class is **shared** by all the objects:

```console
>>> class Dog:
...     tricks = []
...     def add(self, t): self.tricks.append(t)
>>> a, b = Dog(), Dog()
>>> a.add("sit")
>>> b.tricks
['sit']
```

`@classmethod` receives the class, and is used for other ways of creating objects: `Money.parse("12.50 EUR")`.

## Dataclasses

They write `__init__`, `__repr__` and `__eq__` for you:

```console
>>> @dataclass
... class Point:
...     x: int
...     y: int = 0
>>> Point(1), Point(1) == Point(1, 0), Point("a")
(Point(x=1, y=0), True, Point(x='a', y=0))
```

The types are **not checked** when the program runs (exercise 08). A default value that can change is not allowed:

```console
>>> @dataclass
... class Bad:
...     items: list = []
ValueError: mutable default <class 'list'> for field items is not allowed: use default_factory
```

Write `items: list = field(default_factory=list)`. `__post_init__` runs at the end of `__init__`, and is the place to check the data.

With `frozen=True`, the object cannot change, so it can be in a set, or be the key of a dict:

```console
>>> p.x = 2
dataclasses.FrozenInstanceError: cannot assign to field 'x'
>>> {P(1), P(1)}
{P(x=1)}
```

### Values and entities

- A **value** is what it contains: an amount, a date, a point. Two equal ones are interchangeable. Use a frozen dataclass.
- An **entity** has an identity, and changes: an account, a user. Two accounts with the same balance are not the same one. Use a normal class.

## Special methods

Python calls them when you use its syntax:

| You write | It calls |
|-----------|----------|
| `str(x)`, `repr(x)` | `__str__`, for people; `__repr__`, for programmers |
| `x == y`, `x < y` | `__eq__`, `__lt__` |
| `x + y` | `x.__add__(y)`, and, if it does not know, `y.__radd__(x)` |
| `len(x)`, `for i in x`, `i in x`, `x[k]` | `__len__`, `__iter__`, `__contains__`, `__getitem__` |
| `if x` | `__bool__`, or else `__len__` |
| `x()` | `__call__` |

"I do not know" is said by **returning** `NotImplemented`, and not by raising an error. Python then tries with the other object, and, if neither knows, it raises the `TypeError`:

```console
>>> 1 + "a"
TypeError: unsupported operand type(s) for +: 'int' and 'str'
```

If you define `__eq__`, the class loses `__hash__`, unless you write it. Two objects that are equal must have the same hash.

## Inheritance

```py
class CreditAccount(Account):
    def __init__(self, owner, limit):
        super().__init__(owner)
        self.limit = limit
```

`super()` is the next class in the order of `__mro__`. With several parents, it is not always the parent:

```console
>>> D().hi(), [c.__name__ for c in D.__mro__]
(['B', 'C', 'A'], ['D', 'B', 'C', 'A', 'object'])
```

Inherit only if the new class can be used **wherever** the old one is. To reuse code, it is usually better to have an object inside another one. Python does not need a common parent: if an object has the method, it works ("duck typing").

## Enums

```console
>>> Color(1), Color["RED"], Color.RED.name, list(Color)
(<Color.RED: 1>, <Color.RED: 1>, 'RED', [<Color.RED: 1>, <Color.BLUE: 2>])
>>> Color(3)
ValueError: 3 is not a valid Color
```

A mistake such as `Color.RDE` is an error at once, while `"rde"` is just another string. Compare them with `is`.

## Debugging tips

- `vars(x)` shows the attributes of an object, and `type(x).__mro__`, its classes.
- Write a good `__repr__`. It is what you will see in the debugger, in the logs and in pytest.

## Common pitfalls

- Forgetting `self`: `balance = 3` inside a method is a local variable.
- A property that is slow, or changes something. Nobody expects it.
- `slots=True` saves memory, and turns a mistake such as `p.colour = 1` into an error.

## Further reading

- [docs.python.org/3/reference/datamodel.html](https://docs.python.org/3/reference/datamodel.html), all the special methods
- [docs.python.org/3/library/dataclasses.html](https://docs.python.org/3/library/dataclasses.html)

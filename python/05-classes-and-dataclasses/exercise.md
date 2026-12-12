# 05 · Exercise: money and accounts

## Dependencies

- Python ≥ 3.12, and `uv`: `curl -LsSf https://astral.sh/uv/install.sh | sh` (Linux), `brew install uv` (macOS)
- `pytest`: `uv add --dev pytest`

## Goal

Write a value, `Money`, and an entity, `Account`, which uses it.

## Requirements

In `money.py`:

1. `Currency` is an enum with `EUR`, `USD` and `JPY`. Each one knows its symbol and its decimals: 2, 2 and 0.
2. `Money(amount, currency=Currency.EUR)` is a frozen dataclass. The amount can be a `str`, an `int` or a `Decimal`, and is rounded to the decimals of the currency, to the even one in case of a tie. A `float` raises `TypeError`.
3. `Money.parse("12.50 USD")` creates one, or raises `ValueError`. `str(Money("1234.5"))` is `1,234.50 €`.
4. It can be added, subtracted, negated, compared, sorted, and multiplied by an `int` or a `Decimal` from both sides. `sum()` works. Zero is false. Mixing currencies raises `ValueError`, except with `==`, and mixing types, `TypeError`.

In `bank.py`:

5. `Account(owner, currency)` has `deposit`, `withdraw` and `balance`, which cannot be assigned. Amounts must be positive. If there is not enough money, `withdraw` raises `InsufficientFunds`, with both amounts in the message.
6. `for movement in account` gives the movements, with `amount` (negative in withdrawals), `concept` and `day`. `len(account)` counts them. `repr` is `Account('Ana', 70.00 €)`.
7. `transfer(other, amount)` moves money. If it fails, **neither** of the two accounts changes.
8. `CreditAccount(owner, limit)` can be in debt up to the limit. `SavingsAccount(owner, withdrawals=3)` allows only that number of withdrawals, and one that fails does not count. Neither of them repeats the code of `Account`.

## How to check it

```console
$ cp -r /path/to/guides/python/05-classes-and-dataclasses/solution/tests .
$ uv run python -m pytest -q
.................                                                        [100%]
17 passed in 0.03s
```

The references are [`solution/money.py`](solution/money.py) and [`solution/bank.py`](solution/bank.py).

## Questions

1. Why does `Money` not use `@dataclass(order=True)`?
2. What happens with `sum([Money(1)])` without `__radd__`?
3. The balance is computed each time. When would that be a problem, and what would you risk by storing it?
4. Can a `SavingsAccount` be used wherever an `Account` is expected?

## Stretch goals

- `Money.split(n)`, with parts that add up exactly (exercise 03).
- Convert between currencies, with a table of rates as an argument. Which class should do it?

"""Amounts of money: values that cannot change, and that cannot be mixed up."""

from dataclasses import dataclass
from decimal import ROUND_HALF_EVEN, Decimal, InvalidOperation
from enum import Enum


class Currency(Enum):
    """The value is the number of decimals."""

    EUR = 2, "€"
    USD = 2, "$"
    JPY = 0, "¥"

    def __init__(self, decimals, symbol):
        self.decimals = decimals
        self.symbol = symbol


# frozen: it cannot change, so it can be the key of a dict. order is not used, because
# it would compare amounts of different currencies.
@dataclass(frozen=True, slots=True)
class Money:
    amount: Decimal
    currency: Currency = Currency.EUR

    def __post_init__(self):
        if isinstance(self.amount, float):
            raise TypeError("use a str, an int or a Decimal: a float is not exact")
        unit = Decimal(1).scaleb(-self.currency.decimals)
        amount = Decimal(self.amount).quantize(unit, rounding=ROUND_HALF_EVEN)
        # In a frozen class, this is the way to correct a field while it is created.
        object.__setattr__(self, "amount", amount)

    @classmethod
    def parse(cls, text):
        """Create one from a text such as "12.50 EUR"."""
        try:
            amount, code = text.split()
            return cls(Decimal(amount), Currency[code])
        except (ValueError, KeyError, InvalidOperation):
            raise ValueError(f"not an amount of money: {text!r}") from None

    def _amount_of(self, other):
        if self.currency is not other.currency:
            raise ValueError(
                f"{self.currency.name} and {other.currency.name} cannot be mixed"
            )
        return other.amount

    # NotImplemented is not an error: Python then asks the other object, and, if it does
    # not know either, it raises TypeError.
    def __add__(self, other):
        if not isinstance(other, Money):
            return NotImplemented
        return Money(self.amount + self._amount_of(other), self.currency)

    def __radd__(self, other):
        return self if other == 0 else NotImplemented  # sum() starts with 0

    def __sub__(self, other):
        if not isinstance(other, Money):
            return NotImplemented
        return Money(self.amount - self._amount_of(other), self.currency)

    def __mul__(self, factor):
        if not isinstance(factor, int | Decimal):
            return NotImplemented
        return Money(self.amount * factor, self.currency)

    __rmul__ = __mul__

    def __neg__(self):
        return self * -1

    def __lt__(self, other):
        if not isinstance(other, Money):
            return NotImplemented
        return self.amount < self._amount_of(other)

    def __le__(self, other):
        return self == other or self < other

    def __bool__(self):
        return bool(self.amount)

    def __str__(self):
        return f"{self.amount:,} {self.currency.symbol}"

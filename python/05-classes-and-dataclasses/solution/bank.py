"""Accounts: objects with an identity, and whose state changes."""

from dataclasses import dataclass, field
from datetime import date

from money import Currency, Money


class InsufficientFunds(Exception):
    pass


@dataclass(frozen=True)
class Movement:
    amount: Money
    concept: str
    day: date = field(default_factory=date.today)


class Account:
    """An account. Its balance is never stored: it is the sum of the movements."""

    def __init__(self, owner, currency=Currency.EUR):
        self.owner = owner
        self.currency = currency
        self._movements = []

    @property
    def balance(self):
        return sum((m.amount for m in self._movements), Money(0, self.currency))

    @property
    def available(self):
        """What can be withdrawn. The subclasses can change it."""
        return self.balance

    def deposit(self, amount, concept="deposit"):
        self._add(amount, concept)

    def withdraw(self, amount, concept="withdrawal"):
        if amount > self.available:
            raise InsufficientFunds(f"{amount} requested, {self.available} available")
        self._add(amount, concept, sign=-1)

    def transfer(self, other, amount):
        """Move money to another account. If it fails, neither of them changes."""
        if other is self:
            raise ValueError("the two accounts are the same")
        if other.currency is not self.currency:
            raise ValueError("the accounts have different currencies")
        self.withdraw(amount, f"to {other.owner}")
        other.deposit(amount, f"from {self.owner}")

    def _add(self, amount, concept, *, sign=1):
        if amount <= Money(0, self.currency):
            raise ValueError(f"the amount must be positive: {amount}")
        self._movements.append(Movement(sign * amount, concept))

    # With these two, an account works in a for, and with len, list, sorted...
    def __iter__(self):
        return iter(self._movements)

    def __len__(self):
        return len(self._movements)

    def __repr__(self):
        return f"{type(self).__name__}({self.owner!r}, {self.balance})"


class CreditAccount(Account):
    """An account that can be in debt, up to a limit."""

    def __init__(self, owner, limit):
        super().__init__(owner, limit.currency)
        self.limit = limit

    @property
    def available(self):
        return super().available + self.limit


class SavingsAccount(Account):
    """An account that only allows some withdrawals."""

    def __init__(self, owner, currency=Currency.EUR, *, withdrawals=3):
        super().__init__(owner, currency)
        self.withdrawals_left = withdrawals

    def withdraw(self, amount, concept="withdrawal"):
        if not self.withdrawals_left:
            raise InsufficientFunds("there are no withdrawals left")
        super().withdraw(amount, concept)
        self.withdrawals_left -= 1  # only if it did not fail

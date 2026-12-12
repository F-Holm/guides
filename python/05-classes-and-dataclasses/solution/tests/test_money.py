from dataclasses import FrozenInstanceError
from decimal import Decimal

import pytest
from money import Currency, Money


def test_creation():
    assert Money("1.5") == Money(Decimal("1.50"), Currency.EUR)
    assert str(Money("1234.5")) == "1,234.50 €"
    assert str(Money(1500, Currency.JPY)) == "1,500 ¥"
    assert Money("0.125") == Money("0.12")
    with pytest.raises(TypeError):
        Money(0.1)


def test_parse():
    assert Money.parse("12.50 USD") == Money("12.5", Currency.USD)
    for wrong in ("", "12.50", "x EUR", "1 XYZ", "1 2 EUR"):
        with pytest.raises(ValueError, match="not an amount"):
            Money.parse(wrong)


def test_arithmetic():
    assert Money("0.10") + Money("0.20") == Money("0.30")
    assert Money(1) - Money(3) == -Money(2)
    assert 3 * Money("1.10") == Money("1.10") * 3 == Money("3.30")
    assert Money(10) * Decimal("0.21") == Money("2.10")
    assert sum([Money(1), Money(2)]) == Money(3)


def test_different_currencies():
    for operation in (
        lambda a, b: a + b,
        lambda a, b: a - b,
        lambda a, b: a < b,
        lambda a, b: a >= b,
    ):
        with pytest.raises(ValueError, match="cannot be mixed"):
            operation(Money(1), Money(1, Currency.USD))
    assert Money(1) != Money(1, Currency.USD)


def test_other_types():
    for operation in (lambda: Money(1) + 1, lambda: Money(1) * 1.5, lambda: Money(1) < 2):
        with pytest.raises(TypeError):
            operation()
    assert Money(1) != 1


def test_it_is_a_value():
    with pytest.raises(FrozenInstanceError):
        Money(1).amount = 2
    assert len({Money(1), Money("1.00"), Money(2)}) == 2
    assert sorted([Money(3), Money(1), Money(2)]) == [Money(1), Money(2), Money(3)]
    assert not Money(0)
    assert Money("0.01")

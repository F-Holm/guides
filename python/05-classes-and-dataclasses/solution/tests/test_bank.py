from datetime import date

import pytest
from bank import Account, CreditAccount, InsufficientFunds, SavingsAccount
from money import Currency, Money


@pytest.fixture
def account():
    account = Account("Ana")
    account.deposit(Money(100), "salary")
    return account


def test_movements(account):
    account.withdraw(Money(30), "books")
    assert account.balance == Money(70)
    assert len(account) == 2
    assert [(m.amount, m.concept) for m in account] == [
        (Money(100), "salary"),
        (Money(-30), "books"),
    ]
    assert next(iter(account)).day == date.today()
    assert repr(account) == "Account('Ana', 70.00 €)"


def test_the_balance_cannot_be_assigned(account):
    with pytest.raises(AttributeError):
        account.balance = Money(1000)


def test_accounts_do_not_share_movements(account):
    assert len(Account("Eva")) == 0


def test_not_enough(account):
    with pytest.raises(InsufficientFunds, match=r"100.01 € requested, 100.00 € available"):
        account.withdraw(Money("100.01"))
    account.withdraw(Money(100))
    assert not account.balance


@pytest.mark.parametrize("amount", [Money(0), Money(-5), Money(5, Currency.USD)])
def test_wrong_amounts(account, amount):
    with pytest.raises(ValueError):
        account.deposit(amount)
    with pytest.raises(ValueError):
        account.withdraw(amount)
    assert len(account) == 1


def test_transfer(account):
    eva = Account("Eva")
    account.transfer(eva, Money(40))
    assert (account.balance, eva.balance) == (Money(60), Money(40))
    assert [m.concept for m in eva] == ["from Ana"]


def test_a_transfer_that_fails_changes_nothing(account):
    eva, bob = Account("Eva"), Account("Bob", Currency.USD)
    with pytest.raises(InsufficientFunds):
        account.transfer(eva, Money(101))
    with pytest.raises(ValueError):
        account.transfer(bob, Money(10))
    with pytest.raises(ValueError):
        account.transfer(account, Money(10))
    assert [len(a) for a in (account, eva, bob)] == [1, 0, 0]


def test_credit():
    account = CreditAccount("Ana", limit=Money(50))
    account.withdraw(Money(50))
    assert account.balance == Money(-50)
    with pytest.raises(InsufficientFunds):
        account.withdraw(Money("0.01"))
    assert repr(account) == "CreditAccount('Ana', -50.00 €)"


def test_savings():
    account = SavingsAccount("Ana", withdrawals=1)
    account.deposit(Money(10))
    with pytest.raises(InsufficientFunds):
        account.withdraw(Money(11))
    account.transfer(Account("Eva"), Money(4))
    with pytest.raises(InsufficientFunds, match="no withdrawals left"):
        account.withdraw(Money(1))
    assert account.balance == Money(6)

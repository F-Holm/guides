"""A shopping cart that reads commands from stdin."""

import sys
from decimal import Decimal, InvalidOperation

from basics import table


def execute(cart, line):
    """Run a command. Change the cart, and return what has to be printed."""
    match line.split():
        case []:
            return ""
        case ["add", units, name, price] if units.isdecimal() and int(units) > 0:
            try:
                price = Decimal(price)
            except InvalidOperation:
                return f"wrong price: {price}"
            if not price.is_finite() or price < 0:
                return f"wrong price: {price}"
            before, _ = cart.get(name, (0, None))
            cart[name] = (before + int(units), price)
            return ""
        case ["add", name, price]:
            return execute(cart, f"add 1 {name} {price}")
        case ["remove" | "rm", name]:
            return "" if cart.pop(name, None) else f"there is no {name}"
        case ["show"]:
            rows = [
                [units, name, units * price]
                for name, (units, price) in sorted(cart.items())
            ]
            total = sum((amount for _, _, amount in rows), Decimal(0))
            return table([*rows, ["", "total", total]])
        case [command, *_]:
            return f"wrong command: {command}"


def main():
    cart = {}
    for line in sys.stdin:
        if output := execute(cart, line):
            print(output)


if __name__ == "__main__":
    main()

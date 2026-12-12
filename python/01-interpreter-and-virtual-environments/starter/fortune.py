"""Prints a random piece of advice. It does not work yet."""

import random

import cowsay

ADVICE = [
    "Read the last line of the error first.",
    "One virtual environment for each project.",
    "Write down the versions that work.",
]

cowsay.cow(random.choice(ADVICE))

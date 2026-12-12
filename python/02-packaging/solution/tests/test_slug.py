import io
import tomllib

import pytest
import slug
from slug.cli import main


@pytest.mark.parametrize(
    ("title", "expected"),
    [
        ("Hello, World!", "hello-world"),
        ("The Old Man and the Sea", "old-man-sea"),
        ("  Crème   Brûlée ", "creme-brulee"),
        ("Don't panic", "dont-panic"),
        ("Π is 3.14", "p-is-3-14"),
        ("To and from", "to-and-from"),
        ("", ""),
    ],
)
def test_slugify(title, expected):
    assert slug.slugify(title) == expected


def test_keep():
    assert slug.slugify("The Sea", keep_stopwords=True) == "the-sea"


def test_version_is_the_one_of_pyproject():
    with open("pyproject.toml", "rb") as file:
        assert slug.__version__ == tomllib.load(file)["project"]["version"]


def test_command(capsys, monkeypatch):
    assert main(["The Sea", "A Man"]) == 0
    assert main(["-k", "The Sea"]) == 0
    monkeypatch.setattr("sys.stdin", io.StringIO("One Two\nThree\n"))
    assert main([]) == 0
    assert capsys.readouterr().out == "sea\nman\nthe-sea\none-two\nthree\n"

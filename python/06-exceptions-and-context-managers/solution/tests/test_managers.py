import os
import time

import pytest
from managers import Timer, atomic_write, ignore, transaction


def test_atomic_write(tmp_path):
    path = tmp_path / "data.txt"
    path.write_text("old")
    path.chmod(0o640)
    with atomic_write(path) as file:
        file.write("nuevo año")
        assert path.read_text() == "old"
    assert path.read_text("utf-8") == "nuevo año"
    assert path.stat().st_mode & 0o777 == 0o640
    assert os.listdir(tmp_path) == ["data.txt"]


def test_atomic_write_creates_the_file(tmp_path):
    with atomic_write(tmp_path / "new") as file:
        file.write("x")
    assert (tmp_path / "new").read_text() == "x"


@pytest.mark.parametrize("error", [ValueError, KeyboardInterrupt])
def test_atomic_write_fails(tmp_path, error):
    path = tmp_path / "data.txt"
    path.write_text("old")
    with pytest.raises(error), atomic_write(path) as file:
        file.write("half")
        raise error
    assert path.read_text() == "old"
    assert os.listdir(tmp_path) == ["data.txt"]


def test_timer():
    with Timer() as timer:
        time.sleep(0.05)
    assert 0.04 < timer.seconds < 1
    with pytest.raises(ZeroDivisionError), Timer() as timer:
        1 / 0  # noqa: B018
    assert timer.seconds < 1


def test_ignore():
    with ignore(KeyError, OSError) as ignored:
        os.stat("/nothing/at/all")
    assert isinstance(ignored.error, FileNotFoundError)
    with ignore(KeyError) as ignored:
        pass
    assert ignored.error is None
    with pytest.raises(ValueError), ignore(KeyError):
        int("x")


def test_transaction():
    data = {"a": [1], "b": 2}
    with transaction(data):
        data["a"].append(2)
    assert data == {"a": [1, 2], "b": 2}

    same = data
    with pytest.raises(KeyError), transaction(data):
        data["a"].append(3)
        del data["b"]
        data["nothing"]
    assert same == {"a": [1, 2], "b": 2}


def test_transaction_with_a_list():
    items = [3, 1]
    with pytest.raises(TypeError), transaction(items):
        items.append("x")
        items.sort()
    assert items == [3, 1]


def test_nested_transactions():
    data = {}
    with transaction(data):
        data["a"] = 1
        with ignore(ValueError), transaction(data):
            data["b"] = 2
            raise ValueError
        data["c"] = 3
    assert data == {"a": 1, "c": 3}

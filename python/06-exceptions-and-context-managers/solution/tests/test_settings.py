import pytest
from settings import LineError, SettingsError, load


@pytest.fixture
def write(tmp_path):
    def write(text):
        path = tmp_path / "app.conf"
        path.write_text(text)
        return path

    return write


def test_load(write):
    path = write("# a comment\nport = 80\n\nhost=a=b\ndebug = no\ntimeout = 1.5\n")
    assert load(path) == {"port": 80, "host": "a=b", "debug": False, "timeout": 1.5}


def test_all_the_mistakes_at_once(write):
    path = write("port = many\nhost = x\ncolor = red\nnothing\ndebug = maybe\n")
    with pytest.raises(ExceptionGroup, match="4 wrong lines") as info:
        load(path)
    errors = info.value.exceptions
    assert all(isinstance(error, LineError) for error in errors)
    assert [error.number for error in errors] == [1, 3, 4, 5]
    assert str(errors[1]) == "line 3: unknown name: color"
    assert str(errors[2]) == "line 4: the = is missing"
    assert isinstance(errors[0].__cause__, ValueError)


def test_except_star(write):
    numbers = []
    try:
        load(write("a = 1\nb = 2\n"))
    except* LineError as group:
        numbers = [error.number for error in group.exceptions]
    assert numbers == [1, 2]


def test_a_file_that_cannot_be_read(tmp_path):
    with pytest.raises(SettingsError, match="No such file") as info:
        load(tmp_path / "nothing")
    assert isinstance(info.value.__cause__, FileNotFoundError)

"""Reads a file of settings, and reports all its mistakes at once."""


class SettingsError(Exception):
    """The base of all the errors of this module: who calls can catch only this one."""


class LineError(SettingsError):
    """A wrong line. It keeps the data, and not only a text."""

    def __init__(self, number, reason):
        super().__init__(f"line {number}: {reason}")
        self.number = number


def to_bool(text):
    values = {"yes": True, "no": False}
    if text not in values:
        raise ValueError(f"not yes or no: {text!r}")
    return values[text]


TYPES = {"port": int, "host": str, "debug": to_bool, "timeout": float}


def parse_line(line):
    name, separator, value = line.partition("=")
    name, value = name.strip(), value.strip()
    if not separator:
        raise ValueError("the = is missing")
    if name not in TYPES:
        raise ValueError(f"unknown name: {name}")
    return name, TYPES[name](value)


def load(path):
    """Return a dict with the settings of the file."""
    try:
        with open(path, encoding="utf-8") as file:
            lines = file.readlines()
    except OSError as error:
        # `from` keeps the original error as the cause.
        raise SettingsError(f"cannot read {path}: {error.strerror}") from error

    settings, errors = {}, []
    for number, line in enumerate(lines, start=1):
        if not line.strip() or line.startswith("#"):
            continue
        try:
            name, value = parse_line(line)
        except ValueError as error:
            wrong = LineError(number, str(error))
            wrong.__cause__ = error  # the same as `raise ... from`, without raising it
            errors.append(wrong)
        else:
            settings[name] = value
    if errors:
        raise ExceptionGroup(f"{path}: {len(errors)} wrong lines", errors)
    return settings

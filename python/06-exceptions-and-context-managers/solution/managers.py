"""Context managers: what has to be done at the end, whatever happens."""

import contextlib
import copy
import os
import tempfile
import time
from pathlib import Path


@contextlib.contextmanager
def atomic_write(path, *, encoding="utf-8"):
    """Give a file to write to. If the block ends well, it replaces `path`.

    If there is an error, `path` stays as it was, and nothing is left over.
    """
    path = Path(path)
    # In the same folder: os.replace is only atomic in the same file system.
    descriptor, name = tempfile.mkstemp(dir=path.parent, prefix=f".{path.name}.")
    try:
        with open(descriptor, "w", encoding=encoding) as file:
            if path.exists():
                os.chmod(name, path.stat().st_mode)
            yield file
            file.flush()
            os.fsync(file.fileno())
        os.replace(name, path)
    except BaseException:  # also Ctrl-C. It goes on afterwards
        os.unlink(name)
        raise


class Timer:
    """Measure a block: `with Timer() as t: ...`, and then `t.seconds`."""

    def __enter__(self):
        self._start = time.perf_counter()
        return self

    def __exit__(self, *_):
        self.seconds = time.perf_counter() - self._start
        # It returns None, which is false: the errors of the block go on.


class ignore:  # in lower case, because it is used like a function
    """Ignore some types of errors. `.error` has the one ignored, or None."""

    def __init__(self, *types):
        self.types = types
        self.error = None

    def __enter__(self):
        return self

    def __exit__(self, type_, error, traceback):
        if type_ is not None and issubclass(type_, self.types):
            self.error = error
            return True  # the error stops here
        return False


@contextlib.contextmanager
def transaction(data):
    """Undo all the changes of a dict or a list if the block fails."""
    backup = copy.deepcopy(data)
    try:
        yield data
    except BaseException:
        data.clear()
        # The same object: there can be other names for it.
        if isinstance(data, dict):
            data.update(backup)
        else:
            data.extend(backup)
        raise

# 01 · The interpreter and virtual environments

## Goals

- Run Python in its different ways.
- Understand where `import` looks for modules.
- Create a virtual environment, and install packages in it with `pip`.
- Read a traceback.

## Running Python

| | |
|---|---|
| `python3` | the REPL: type an expression, and see its value. `exit()` or Ctrl-D to leave |
| `python3 file.py` | a file |
| `python3 -c 'print(1)'` | code from the command line |
| `python3 -m NAME` | a module, wherever it is installed: `-m venv`, `-m pip`, `-m http.server` |
| `python3 -i file.py` | run the file, and then stay in the REPL, with its variables |

```console
>>> 1 + 1
2
>>> x = [3]
>>> x
[3]
>>> _          # the last value
[3]
>>> help(len)
```

Python compiles the code to bytecode, and runs it in its virtual machine. The bytecode of the modules that you import is kept in `__pycache__/`. You can delete it at any time, and it must not be in Git.

### `__name__`

A file can be run, or imported by another. In the first case, its variable `__name__` is `"__main__"`:

```console
$ echo 'print(__name__)' > m.py
$ python3 m.py
__main__
$ python3 -c 'import m'
m
```

That is why many files end like this, so that importing them does nothing:

```py
if __name__ == "__main__":
    main()
```

## Where `import` looks

In the folders of `sys.path`, in order:

```console
$ python3 -c 'import sys; print(*sys.path, sep="\n")'

/usr/local/lib/python312.zip
/usr/local/lib/python3.12
/usr/local/lib/python3.12/lib-dynload
/usr/local/lib/python3.12/site-packages
```

1. The folder **of the script**. With `-c` and `-m`, the current folder (here, the empty line).
2. The standard library.
3. `site-packages`, where `pip` installs.

As your folder is first, a file of yours called `random.py` hides the one of the standard library, for you, and for all the packages that import it.

## Virtual environments

If you install packages for the whole system, two projects cannot use different versions, and you can break programs of the system. On Debian, Ubuntu and Fedora, `pip` refuses: `error: externally-managed-environment`.

A virtual environment is a folder with its own `site-packages`:

```console
$ python3 -m venv .venv
$ source .venv/bin/activate          # Windows: .venv\Scripts\Activate.ps1
(.venv) $ pip install cowsay
(.venv) $ deactivate
```

There is no magic in it:

```console
$ cat .venv/pyvenv.cfg
home = /usr/local/bin
include-system-site-packages = false
version = 3.12.16
$ ls -l .venv/bin/python3
.venv/bin/python3 -> /usr/local/bin/python3
```

When Python starts, it looks for `pyvenv.cfg` next to the program with which it was called. If it finds it, `sys.prefix` is that folder, and the packages come from there. The standard library is still the one of `sys.base_prefix`.

`activate` only puts `.venv/bin` first in `PATH`. It is optional: `.venv/bin/python script.py` does the same, which is useful in scripts and services.

An environment is disposable. It does not go to Git, and it cannot be moved to another folder. If it breaks, delete it, and create it again.

## `pip`

| | |
|---|---|
| `pip install NAME`, `NAME==6.1`, `'NAME>=6,<7'` | install |
| `pip install -r requirements.txt` | everything that the file lists |
| `pip list`, `pip show -f NAME` | what there is, and its files |
| `pip freeze` | the exact versions, in the format of `requirements.txt` |
| `pip install --upgrade NAME`, `pip uninstall NAME` | |

`python -m pip` is safer than `pip`: you know for which Python it installs.

Packages come from [pypi.org](https://pypi.org), where anybody can publish. Check the name letter by letter: installing a package can run its code.

## Reading a traceback

```
Traceback (most recent call last):
  File "/home/ana/p/fortune.py", line 13, in <module>
    cowsay.cow(random.choice(ADVICE))
               ^^^^^^^^^^^^^
AttributeError: module 'random' has no attribute 'choice'
```

Start from the end: the last line says what happened. Above it, where. If there are several levels, the last one is the deepest, and the first one, where the program started.

## Debugging tips

- `python3 -c 'import NAME; print(NAME.__file__)'` says which file you are really importing.
- `which -a python3` lists all of them, in the order of `PATH`.
- `python3 -m site` summarizes the paths. `python3 -X importtime` says what is slow when starting.
- `python3 -I` ignores the current folder and the variables `PYTHON...`. If the error disappears with it, look there.

## Common pitfalls

- `ModuleNotFoundError` after installing: `pip` and `python` belong to different environments.
- Calling your file like a module: `random.py`, `email.py`, `queue.py`, `test.py`.
- `sudo pip install`. Never.

## Further reading

- [docs.python.org/3/tutorial](https://docs.python.org/3/tutorial/), chapters 1 and 2
- [docs.python.org/3/library/venv.html](https://docs.python.org/3/library/venv.html)

# 01 · Exercise: repair an environment

## Dependencies

- Python ≥ 3.12, with `venv` and `pip`: `sudo apt install python3-venv python3-pip` (Debian/Ubuntu), `sudo dnf install python3 python3-pip` (Fedora), `brew install python@3.12` (macOS)
- `cowsay`, which you will install in the environment

## Goal

Somebody sent you a small program, and "it worked on their computer". Make it work on yours, and write a script that helps to diagnose these problems.

## Setup

Copy the [`starter/`](starter) folder to your own place.

## Requirements

1. Create a virtual environment in `.venv`, and activate it.

2. Install what `requirements.txt` asks for. It fails. Read the message, choose the newest version that exists, and write it down in the file, exactly.

3. Run `fortune.py`. It fails too. Find out why, **without changing `fortune.py`**, and solve it without losing the notes of the other file:

   ```console
   $ python fortune.py
     __________________________________
   | Write down the versions that work. |
     ==================================
                                     \
                                      \
                                        ^__^
                                        (oo)\_______
                                        (__)\       )\/\
                                            ||----w |
                                            ||     ||
   ```

4. Write `envinfo.py`, which prints the version and the path of the interpreter, the folder of the virtual environment, or `none`, and the files next to it that hide a module of the standard library:

   ```console
   $ python envinfo.py
   python       3.12.16
   executable   /home/ana/p/.venv/bin/python
   environment  /home/ana/p/.venv
   hides a module: random.py
   $ deactivate
   $ python3 envinfo.py
   python       3.12.16
   executable   /usr/local/bin/python3
   environment  none
   ```

   `sys.prefix`, `sys.base_prefix` and `sys.stdlib_module_names` have what you need.

## How to check it

In your folder, with the environment active:

```console
$ pip install pytest
$ cp -r /path/to/guides/python/01-interpreter-and-virtual-environments/solution/tests .
$ python -m pytest -q
.....                                                                    [100%]
5 passed in 0.12s
```

The reference is in [`solution/`](solution).

## Questions

1. After `deactivate`, run `.venv/bin/python fortune.py`. Why does it work?
2. Look at `.venv/lib/python3.12/site-packages`. What did `pip` install, besides the package?
3. Does `python -I fortune.py` work, with the original files? Why?
4. Move the folder of the project to another place, and activate the environment. What has broken?

## Stretch goals

- Let `envinfo.py where NAME` say from which file a module would be imported, without importing it (`importlib.util.find_spec`).
- Let it also find folders that hide a module.

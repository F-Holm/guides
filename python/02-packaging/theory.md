# 02 · Packaging

## Goals

- Describe a project in `pyproject.toml`.
- Manage its dependencies, and its environment, with `uv`.
- Understand what a lock file is for.
- Build a wheel, and install it somewhere else.

## `pyproject.toml`

It is the file that describes a Python project, for all the tools:

```toml
[project]
name = "hello"                              # in PyPI. With -
version = "0.1.0"
requires-python = ">=3.12"
dependencies = ["text-unidecode>=1.3"]      # what your users need

[project.scripts]
hello = "hello:main"                        # the command hello = the function main of the module hello

[dependency-groups]
dev = ["pytest>=8"]                         # what only you need

[build-system]
requires = ["uv_build>=0.13,<0.14"]
build-backend = "uv_build"                  # who builds the package. Others: hatchling, setuptools
```

Without `[build-system]`, the project is not a package: an application or a script, which is run in its folder, and not installed.

## `uv`

`uv` does the work of `venv`, `pip`, `pipx` and some others, very fast.

| | |
|---|---|
| `uv init --package hello` | a new project that can be installed. Without `--package`, a simple one |
| `uv add NAME`, `uv add --dev NAME`, `uv remove NAME` | change the dependencies, in the file and in the environment |
| `uv run CMD` | run something in the environment. Before that, it updates it if needed |
| `uv sync` | leave the environment as the lock file says |
| `uv lock --upgrade` | look for newer versions |
| `uv tree` | who depends on whom |
| `uv build` | create the packages in `dist/` |
| `uvx NAME` | run a tool without installing it: `uvx ruff check` |
| `uv tool install NAME` | install a command for the user, in its own environment |

```console
$ uv init --package hello && cd hello
Initialized project `hello` at `/home/ana/hello`
$ uv add 'text-unidecode>=1.3'
Creating virtual environment at: .venv
Resolved 2 packages in 2ms
 + hello==0.1.0 (from file:///home/ana/hello)
 + text-unidecode==1.3
$ uv run hello
Hello from hello!
```

You do not need to activate anything. The environment is in `.venv`, as always, and the editor can use it.

Your own package is installed in **editable** mode: the environment points to your `src/`, so your changes can be seen at once.

## Ranges and exact versions

`pyproject.toml` says what can work: `text-unidecode>=1.3`. `uv.lock` says what is installed, exactly, with the hashes, including the dependencies of the dependencies. Both go to Git. So all the team, and CI, have the same versions.

```console
$ uv sync --locked
error: The lockfile at `uv.lock` needs to be updated, but `--locked` was provided.
```

In CI, use `--locked`: if somebody changed the dependencies without updating the lock file, it fails, and does not install something else.

The lock file is for those who **work** on the project. Who installs your package from PyPI only receives the ranges. So a library must use wide ranges, and never `==`.

## The `src` layout

```
pyproject.toml
src/
    slug/
        __init__.py
        cli.py
        stopwords.txt
tests/
    test_slug.py
```

With the code in `src/`, the tests cannot import it by accident from the current folder. They use the installed package, like the users. If you forgot to include a file, the tests notice.

### Files with data

The package can be installed in any folder, so neither `open("stopwords.txt")` nor a path relative to the project is right:

```py
from importlib.resources import files

text = files("slug").joinpath("stopwords.txt").read_text("utf-8")
```

### The version, only once

```py
from importlib.metadata import version

__version__ = version("guides-slug")  # the name of the project, not of the module
```

## Wheels

```console
$ uv build
Successfully built dist/hello-0.1.0.tar.gz
Successfully built dist/hello-0.1.0-py3-none-any.whl
$ unzip -l dist/hello-0.1.0-py3-none-any.whl
       51  1980-01-01 00:00   hello/__init__.py
       38  1980-01-01 00:00   hello-0.1.0.dist-info/entry_points.txt
      184  1980-01-01 00:00   hello-0.1.0.dist-info/METADATA
      364  1980-01-01 00:00   hello-0.1.0.dist-info/RECORD
```

A wheel (`.whl`) is a zip file. To install it is to extract it in `site-packages`, and to create the commands. Nothing is run. The `.tar.gz` (sdist) has the sources, and needs to be built first.

The name says for whom it is: `py3-none-any` is any Python 3, in any system. One with C code says `cp312-cp312-manylinux_2_28_x86_64`.

To publish it, `uv publish`, with a token of PyPI. Try first with [test.pypi.org](https://test.pypi.org). A version can never be uploaded twice.

## Debugging tips

- `uv tree --invert --package NAME` says who brought a package.
- `uv run python -c 'import slug; print(slug.__file__)'`: your folder, or the installed copy?
- `uv sync -v`, and `uv cache clean` if you suspect the cache.

## Common pitfalls

- `uv pip install NAME` in a project: it is not written anywhere, and the next `uv sync` removes it. Use `uv add`.
- The name of the package and the one of the module can be different: `pip install pillow`, `import PIL`.
- Tests and tools in `dependencies`. All your users would install them.

## Further reading

- [packaging.python.org](https://packaging.python.org), "Writing your pyproject.toml"
- [docs.astral.sh/uv](https://docs.astral.sh/uv/)

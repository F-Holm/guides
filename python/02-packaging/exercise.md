# 02 · Exercise: a package with a command

## Dependencies

- Python ≥ 3.12
- `uv`: `curl -LsSf https://astral.sh/uv/install.sh | sh` (Linux), `brew install uv` (macOS)
- From PyPI, with `uv add`: `text-unidecode`, and `pytest` for the development

## Goal

Create a package that can be installed, with a library, a command, a file with data and tests. The code is small. What matters is all that is around it.

## Requirements

1. The project is called `guides-slug`, and its module, `slug`, with the layout `src/`. Its version is `1.2.0`, and it is written in only one place.

2. `slug.slugify(title)` turns a title into a name for a file or a URL: in lower case, without accents, and with `-` between the words. `text-unidecode` removes the accents, also from other alphabets:

   | `slugify(...)` | |
   |---|---|
   | `"Hello, World!"` | `hello-world` |
   | `"  Crème   Brûlée "` | `creme-brulee` |
   | `"Don't panic"` | `dont-panic` |

3. It leaves out the words of a file `stopwords.txt`, which travels **inside the package**: `a an and at by for from in of on or the to with`. If there are no others, it keeps them all. With `keep_stopwords=True`, it removes none.

4. There is a command, `slug`, which also works as `python -m slug`:

   ```console
   $ slug "The Old Man and the Sea"
   old-man-sea
   $ slug --keep "The Sea" "A Man"
   the-sea
   a-man
   $ printf 'One Two\nThree\n' | slug
   one-two
   three
   $ slug --version
   slug 1.2.0
   ```

   `argparse`, from the standard library, reads the options. `main(arguments=None)` returns the exit code, so the tests can call it.

5. `pytest` is a dependency for the development. Your users do not install it.

6. `uv build` creates the wheel. Installed in another environment, without your folder, everything works.

## How to check it

```console
$ cp -r /path/to/guides/python/02-packaging/solution/tests .
$ uv run pytest -q
............                                                             [100%]
12 passed in 0.12s
```

`test_wheel.py` builds the wheel, and installs it in a new environment. The reference is in [`solution/`](solution).

Try it as a user: `uv tool install .`, use `slug` in another folder, and `uv tool uninstall guides-slug`.

## Questions

1. Read the file of `stopwords.txt` with `open("src/slug/stopwords.txt")`. Which tests fail, and which do not?
2. What is in the file `slug` that the installation creates in `.venv/bin`?
3. In `uv.lock`, where are the hashes, and what do they protect you from?
4. Your package needs `text-unidecode>=1.3`. What could happen to your users if it said `==1.3`?

## Stretch goals

- Publish it in [test.pypi.org](https://test.pypi.org), with another name, and install it from there.
- Build it with another backend, `hatchling`. What changes in the wheel?
- Add an optional dependency: `[project.optional-dependencies]`, so that `pip install 'guides-slug[color]'` prints in colors.

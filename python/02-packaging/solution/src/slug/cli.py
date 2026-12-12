import argparse
import sys

from slug import __version__, slugify


def main(arguments=None):
    """Run the command. Return its exit code."""
    parser = argparse.ArgumentParser(prog="slug", description="Turns titles into names.")
    parser.add_argument("titles", nargs="*", help="if there are none, the lines of stdin")
    parser.add_argument(
        "-k", "--keep", action="store_true", help="keep words such as 'the'"
    )
    parser.add_argument("--version", action="version", version=f"slug {__version__}")
    options = parser.parse_args(arguments)

    for title in options.titles or sys.stdin:
        print(slugify(title, keep_stopwords=options.keep))
    return 0

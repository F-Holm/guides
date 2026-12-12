"""Turns titles into names for files and URLs."""

from importlib.metadata import version

from slug.core import slugify

__all__ = ["slugify"]
__version__ = version("guides-slug")  # written only once, in pyproject.toml

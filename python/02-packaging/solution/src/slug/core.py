import re
from importlib.resources import files

from text_unidecode import unidecode

# The package can be installed anywhere, even inside a zip file. importlib.resources
# finds its files; a path such as "src/slug/stopwords.txt" would not.
STOPWORDS = frozenset(files("slug").joinpath("stopwords.txt").read_text("utf-8").split())


def slugify(title, *, keep_stopwords=False):
    """Return the title in lower case, without accents, with - between the words."""
    words = re.findall(r"[a-z0-9]+", unidecode(title).lower().replace("'", ""))
    if not keep_stopwords:
        # A title with nothing but these words keeps them all.
        words = [word for word in words if word not in STOPWORDS] or words
    return "-".join(words)

"""Prints which Python is running, and from which environment."""

import sys
from pathlib import Path

print("python      ", sys.version.split()[0])
print("executable  ", sys.executable)

# In a virtual environment, sys.prefix is its folder, and sys.base_prefix, the Python that
# created it. Outside, they are the same.
if sys.prefix != sys.base_prefix:
    print("environment ", sys.prefix)
else:
    print("environment  none")

# The folder of the script is the first place where Python looks for modules, so a file
# there hides the module of the standard library with the same name.
here = Path(sys.path[0])
for file in sorted(here.glob("*.py")):
    if file.stem in sys.stdlib_module_names:
        print("hides a module:", file.name)

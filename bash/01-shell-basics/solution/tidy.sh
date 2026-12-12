#!/usr/bin/env bash
# Tidies up the folder that starter/make-mess.sh creates: tidy.sh [DIR]
cd "${1:-downloads}" || exit 1

# 1. Braces create the names, and -p the folders in between.
mkdir -p photos documents archive projects/{alpha,beta}/{src,docs}

# 2. A name with a space is not a problem for a glob: each file is one argument.
mv -- *.jpg *.JPG *.png photos/

# 3. [1-3] is one character, of those three.
mv report-202[1-3].txt archive/
mv report-*.txt documents/

# 4. Without ./ (or --), rm would read -v.txt as options. And without the quotes,
#    what?.txt would also match what1.txt.
rm ./-v.txt "what?.txt"

# 5. ** goes into the folders, after turning it on.
shopt -s globstar
rm ./**/*.log

# 6. A hidden folder is not in *, so it needs its name.
rm -r .cache

# 7.
chmod u+x run.sh
chmod go= private.txt # or 600

# 8. Last, because the list must have everything. The shell creates the file before
#    running ls, so write it somewhere else, or ls would list it too.
ls -p > ../listing.txt
mv ../listing.txt .

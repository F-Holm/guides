#!/usr/bin/env bash
# Creates a folder to tidy up: starter/make-mess.sh [DIR]
dir=${1:-downloads}
if [ -e "$dir" ]; then
    echo "$dir already exists: delete it first" >&2
    exit 1
fi
mkdir -p "$dir/old/deep/er" "$dir/.cache"
cd "$dir" || exit 1
touch beach.jpg "two dogs.jpg" IMG1.JPG logo.png
touch report-2021.txt report-2022.txt report-2023.txt report-2024.txt report-2025.txt report-final.txt
touch debug.log old/install.log old/deep/er/build.log old/deep/er/keep.txt
touch .cache/a .cache/b -- -v.txt "what?.txt" what1.txt
echo '#!/bin/sh' > run.sh
echo "my diary" > private.txt
chmod 644 run.sh private.txt
echo "Created $dir."

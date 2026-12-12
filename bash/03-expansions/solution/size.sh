#!/usr/bin/env bash
# size.sh BYTES: prints them as 1.5 KiB, rounded down, with integers only.

bytes=$((10#${1:?usage: size.sh BYTES}))
units="B  KiBMiBGiBTiB" # three letters for each one
unit=0
tenths=$((bytes * 10)) # 1.5 is 15 tenths

while ((tenths >= 10240 && unit < 4)); do
    tenths=$((tenths / 1024))
    ((unit += 1))
done

name=${units:unit*3:3} # the offset is an arithmetic expression
if ((unit == 0)); then
    echo "$bytes ${name%% *}"
else
    echo "${tenths%?}.${tenths: -1} $name" # everything but the last digit, and the last
fi

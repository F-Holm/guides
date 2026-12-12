#!/bin/sh
# For `git bisect run`: 0 is good, 1 is bad, and 125 is "cannot say, skip it".
sh -n net.sh || exit 125                # it does not even parse
test "$(./net.sh 200)" = 165            # 200 / 1.21 = 165.28

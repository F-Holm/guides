#!/usr/bin/env bash
# valid.sh KIND VALUE: the exit code is 0 if the value is valid, 1 if it is not,
# and 2 if the question makes no sense. KIND: number, port, date, ipv4.

if (($# != 2)); then
    echo "usage: valid.sh KIND VALUE" >&2
    exit 2
fi
kind=$1 value=$2

case $kind in
    number)
        [[ $value =~ ^-?[0-9]+$ ]] # the exit code of the last command is the script's
        ;;
    port)
        # The text first: only then is it safe to use it in arithmetic. {1,5}
        # also avoids numbers that do not fit in 64 bits.
        [[ $value =~ ^[0-9]{1,5}$ ]] && ((10#$value >= 1 && 10#$value <= 65535))
        ;;
    date)
        [[ $value =~ ^([0-9]{4})-([0-9]{2})-([0-9]{2})$ ]] || exit 1
        year=$((10#${BASH_REMATCH[1]}))
        month=$((10#${BASH_REMATCH[2]}))
        day=$((10#${BASH_REMATCH[3]}))
        case $month in
            1 | 3 | 5 | 7 | 8 | 10 | 12) days=31 ;;
            4 | 6 | 9 | 11) days=30 ;;
            2)
                if ((year % 4 == 0 && year % 100 != 0 || year % 400 == 0)); then
                    days=29
                else
                    days=28
                fi
                ;;
            *) exit 1 ;;
        esac
        ((day >= 1 && day <= days))
        ;;
    ipv4)
        # 0 to 255, without zeros at the start
        byte='(25[0-5]|2[0-4][0-9]|1[0-9][0-9]|[1-9]?[0-9])'
        [[ $value =~ ^$byte\.$byte\.$byte\.$byte$ ]]
        ;;
    *)
        echo "valid.sh: unknown kind: $kind" >&2
        exit 2
        ;;
esac

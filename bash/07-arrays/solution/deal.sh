#!/usr/bin/env bash
# deal.sh PLAYERS CARDS: shuffles a pack of 40 Spanish cards, and deals them.
# SEED makes the result repeatable.

if [[ ! ${1-} =~ ^[1-9][0-9]?$ || ! ${2-} =~ ^[1-9][0-9]?$ ]] || (($1 * $2 > 40)); then
    echo "usage: deal.sh PLAYERS CARDS (at most 40 in total)" >&2
    exit 2
fi
players=$1 cards=$2
RANDOM=${SEED:-$RANDOM} # assigning it sets the seed

suits=(Coins Cups Swords Clubs)
ranks=(1 2 3 4 5 6 7 10 11 12)
pack=()
for suit in "${suits[@]}"; do
    pack+=("${ranks[@]/%/ of $suit}") # adds the text at the end of each element
done

# Fisher-Yates: exchange each card, from the last one, with one of those before it.
for ((i = ${#pack[@]} - 1; i > 0; i--)); do
    j=$((RANDOM % (i + 1)))
    card=${pack[i]}
    pack[i]=${pack[j]}
    pack[j]=$card
done

for ((p = 0; p < players; p++)); do
    hand=("${pack[@]:p*cards:cards}")
    printf 'Player %d: %s' "$((p + 1))" "${hand[0]}"
    ((cards > 1)) && printf ', %s' "${hand[@]:1}"
    printf '\n'
done

# gdb -q -x sessions/2-scores.gdb --args ../starter/build/debug/scores
break parse
run
# -l (-location) watches the address, so it survives leaving the scope of `s`.
watch -l s->count if s->count > 5
continue
print s->scores
print s->count
print &s->scores[5] == &s->count

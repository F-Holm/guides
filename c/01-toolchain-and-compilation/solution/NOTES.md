# Notes

**How many lines does `build/main.i` have, and why?**
Several hundred: roughly 600 with glibc, depending on the compiler and library version.
`#include <stdio.h>` pastes the whole header, plus every header it includes, into the
translation unit. Run `wc -l build/main.i` to check yours.

**Which symbols does `nm build/main.o` list as undefined?**

```
                 U greet
                 U greet_count
0000000000000000 T main
                 U printf
```

`greet` and `greet_count` are defined in `greet.o`; `printf` is defined in the C library
(libc), which the compiler driver links automatically.

**What happens if you link only `build/main.o`?**

```
$ cc build/main.o -o build/greet
/usr/bin/ld: build/main.o: in function `main':
main.c:(.text+0x..): undefined reference to `greet'
main.c:(.text+0x..): undefined reference to `greet_count'
collect2: error: ld returned 1 exit status
```

The **linker** (`ld`) produces this error. Every object file compiled fine on its own,
but nothing provides the definitions that `main.o` needs.

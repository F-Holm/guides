# Builds main.c against the Rust library, statically and dynamically.
CFLAGS ?= -std=c17 -Wall -Wextra -Wpedantic -g
TARGET := ../../target/debug

all: main-static main-shared

# The static library contains Rust's standard library, which uses these
# system libraries. `cargo rustc -- --print native-static-libs` lists them.
main-static: main.c $(TARGET)/librunning_stats.a
	$(CC) $(CFLAGS) -I../include -o $@ $^ -lpthread -ldl -lm

# -rpath: where the program looks for the .so when it runs.
main-shared: main.c $(TARGET)/librunning_stats.so
	$(CC) $(CFLAGS) -I../include -o $@ main.c -L$(TARGET) -lrunning_stats -Wl,-rpath,'$$ORIGIN/$(TARGET)'

$(TARGET)/librunning_stats.a $(TARGET)/librunning_stats.so &: $(wildcard ../src/*.rs)
	cargo build -p running-stats
	@touch $(TARGET)/librunning_stats.a $(TARGET)/librunning_stats.so

run: all
	./main-static
	./main-shared

clean:
	rm -f main-static main-shared

.PHONY: all run clean

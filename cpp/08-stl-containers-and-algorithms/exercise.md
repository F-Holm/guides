# 08 · Exercise: access log statistics

## Dependencies

- `g++` ≥ 14 or `clang++` ≥ 18 (C++23: `std::print`, formatting ranges, `std::ranges::to`), `make` or `cmake`

```sh
sudo apt install build-essential clang cmake ninja-build     # Debian/Ubuntu
sudo dnf install gcc-c++ clang cmake ninja-build             # Fedora
xcode-select --install && brew install cmake ninja           # macOS
```

## Goal

Summarize a web server access log, using each standard container for what it is good at and an algorithm instead of each hand-written loop. Then measure how lookups compare between containers.

## Requirements

1. The log has one request per line: `<ip> <method> <path> <status> <bytes> <milliseconds>`, separated by spaces or tabs. Blank lines and lines starting with `#` are ignored.
2. **`logstat::parse_line`** returns `std::optional<Request>`. A line is malformed if:
   - it has the wrong number of fields;
   - a number does not parse completely (`std::from_chars`);
   - the status is not between 100 and 599;
   - the latency is negative.
3. **`logstat::build_report`** fills:
   - the request count, the malformed-line count, and the total bytes (`std::transform_reduce`);
   - a `std::map<int, std::size_t>` by status, printed in order;
   - `std::unordered_map` counts by path and by client IP;
   - a `std::set` of the clients that received a 4xx;
   - the latencies (`std::ranges::transform` with a pointer-to-member projection);
   - the N slowest requests.
4. Algorithms:
   - `top_k` uses `std::partial_sort` (ties ordered by key);
   - `percentile` (nearest rank) uses `std::nth_element`, without modifying the caller's data;
   - `slowest` uses a bounded min-heap (`std::priority_queue`);
   - `drop_if` uses `std::erase_if`;
   - `common_keys` uses `std::ranges::set_intersection`.
5. **`logstat [-n N] [FILE]`** (stdin when FILE is missing or `-`) prints the report shown below. It exits 1 if the file cannot be opened or the option is unknown.
6. **`lookup_bench [N]`** times the same lookups in `std::map`, `std::unordered_map`, a sorted vector (`binary_search`) and, for N ≤ 20 000, an unsorted vector (`std::find`).
7. Tests: unit tests for each function, and `tests/cli.sh`, which compares the full report with `tests/expected.txt` and checks stdin, `-n`, empty input and the errors.

## Example

```
$ ./build/release/logstat tests/access.log
requests 12  malformed 2  bytes 37506
status:
  200      6
  304      2
  401      1
  403      1
  404      1
  500      1
top paths:
      4  /index.html
      2  /api/items
      2  /login
top clients:
      5  203.0.113.7
      3  192.0.2.10
      3  198.51.100.2
latency ms: p50 11.0  p90 120.0  p99 900.0
slowest:
     900.0 ms  GET /api/items 500
     120.0 ms  GET /api/items 200
      55.5 ms  POST /login 200
clients with 4xx: {"192.0.2.10", "198.51.100.2", "198.51.100.9"}
```

## How to test

```sh
make test && make MODE=asan CXX=clang++ test
make clean && CXXFLAGS=-D_GLIBCXX_DEBUG make test   # libstdc++ debug mode: checked iterators
# (in the environment, CXXFLAGS is added to the Makefile's flags; `make CXXFLAGS=...` would replace them)
./build/release/lookup_bench 20000 && ./build/release/lookup_bench 1000000
```

## Stretch goals

- Count requests per minute: add a timestamp field, and use `std::map<std::chrono::sys_seconds, std::size_t>` with `lower_bound`/`upper_bound` for time ranges.
- Replace the `std::map` by status with a `std::flat_map` (C++23, GCC 15) or a `std::array<std::size_t, 600>`, and compare.
- Add `std::flat_set` and a hash map with a `reserve` call to `lookup_bench`.
- Stream the log instead of storing all the lines: which statistics can be computed in one pass with bounded memory, and which cannot (exact percentiles)?

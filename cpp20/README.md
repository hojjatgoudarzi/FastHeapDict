# FastHeapDict for C++20

The C++ implementation is a header-only library with an example, a CTest target, and a benchmark executable.

## Requirements

- A C++20 compiler
- CMake 3.22 or newer

Tested compiler families include GCC and Clang. MSVC is supported by the CMake configuration but was not part of the reference benchmark environment.

## Build and test

Run from the repository root:

```bash
cmake -S cpp20 -B cpp20/build -DCMAKE_BUILD_TYPE=Release
cmake --build cpp20/build -j
ctest --test-dir cpp20/build --output-on-failure
```

Run the example:

```bash
./cpp20/build/fastheapdict_example
```

Show benchmark options:

```bash
./cpp20/build/FastHeapDict --help
```

## Library use

```cpp
#include <fastheapdict/fast_heap_dict.hpp>
#include <iostream>
#include <string>

int main() {
    fastheapdict::FastHeapDict<std::string, double> queue;
    queue.insert_or_assign("task-a", 10.0);
    queue.insert_or_assign("task-b", 4.0);
    queue.decrease_key("task-a", 2.0);

    while (!queue.empty()) {
        const auto item = queue.pop();
        std::cout << item.key << ": " << item.priority << '\n';
    }
}
```

## Native optimization for benchmark reproduction

For local performance experiments, enable CPU-specific optimization:

```bash
cmake -S cpp20 -B cpp20/build-native \
  -DCMAKE_BUILD_TYPE=Release \
  -DFASTHEAPDICT_NATIVE_OPTIMIZATION=ON
cmake --build cpp20/build-native -j
ctest --test-dir cpp20/build-native --output-on-failure
```

Do not distribute binaries built with `-march=native`, because they may not run on a different CPU.

## Run all benchmark experiments

```bash
./cpp20/build-native/FastHeapDict \
  --self-test \
  --experiments all \
  --trials 3 \
  --pq-trials 5 \
  --random-trials 3 \
  --pq-density-ratio 0.10 \
  --node-density-ratio 0.25 \
  --node-values "500,1000,1500,2000,2500,3000" \
  --density-n 1500 \
  --density-values "1.0,0.75,0.50,0.35,0.25,0.15,0.10,0.075,0.05,0.03" \
  --pq-n 1500 \
  --random-n 1500 \
  --random-density-ratio 0.25 \
  --random-graph-seeds "11,22,33,44,55" \
  --csv benchmarks/cpp20/csv/benchmark_results_cpp20_new.csv \
  --output benchmarks/cpp20/csv/benchmark_output_cpp20_new.txt
```

A complete benchmark and plotting guide is available in [`../docs/RUNNING_BENCHMARKS.md`](../docs/RUNNING_BENCHMARKS.md).

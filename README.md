# FastHeapDict

**Permanent slot indexing for efficient decrease-key operations in indexed priority queues.**

FastHeapDict is a research implementation of an indexed binary min-heap in Python and C++20. It coordinates three structures:

1. a hash table from key to permanent slot;
2. an array from permanent slot to current heap position;
3. a binary min-heap whose entries store priority, key, and permanent slot.

Heap movement updates arrays rather than repeatedly hashing keys during bubble-up and bubble-down.

## Repository layout

- `python/` — installable Python package, tests, and examples.
- `cpp20/` — header-only C++20 implementation, example, tests, and benchmark executable.
- `benchmarks/` — canonical CSV data, captured console output, plotting scripts, and generated figures.
- `paper/` — LaTeX source for the accompanying manuscript.
- `docs/` — benchmark instructions, implementation reports, release checklist, and validation report.

## Python library installation

From PyPI after publication:

```bash
python -m pip install fastheapdict
```

From a cloned repository:

```bash
git clone https://github.com/<your-username>/FastHeapDict.git
cd FastHeapDict/python
python -m pip install .
```

Basic use:

```python
from fastheapdict import FastHeapDict

queue = FastHeapDict()
queue["task-a"] = 10
queue["task-b"] = 4
queue.decrease_key("task-a", 2)

while queue:
    key, priority = queue.popitem()
    print(key, priority)
```

Expected order:

```text
task-a 2
task-b 4
```

See [`python/README.md`](python/README.md) for installation, API details, testing, and benchmark commands.

## C++20 library use

```cpp
#include <fastheapdict/fast_heap_dict.hpp>

fastheapdict::FastHeapDict<int, double> queue;
queue.insert_or_assign(10, 5.0);
queue.decrease_key(10, 2.0);
auto item = queue.pop();
```

Build and test from the repository root:

```bash
cmake -S cpp20 -B cpp20/build -DCMAKE_BUILD_TYPE=Release
cmake --build cpp20/build -j
ctest --test-dir cpp20/build --output-on-failure
./cpp20/build/fastheapdict_example
./cpp20/build/FastHeapDict --help
```

See [`cpp20/README.md`](cpp20/README.md) for compiler requirements and full benchmark commands.

## Reproducing the benchmark suite

The exact Python and C++20 commands are documented in:

- [`docs/RUNNING_BENCHMARKS.md`](docs/RUNNING_BENCHMARKS.md)
- [`benchmarks/README.md`](benchmarks/README.md)

The committed CSV files are the canonical measurements used by the plots and manuscript tables. New benchmark runs should use new output filenames so the reference data is not overwritten accidentally.

## Tests

Python:

```bash
cd python
python -m pip install ".[test,benchmark]"
python -m pytest
python -m fastheapdict --self-test --experiments 1 --node-values "100" --trials 1 --csv ../benchmark_smoke_python.csv
```

C++20:

```bash
cmake -S cpp20 -B cpp20/build -DCMAKE_BUILD_TYPE=Release
cmake --build cpp20/build -j
ctest --test-dir cpp20/build --output-on-failure
./cpp20/build/FastHeapDict --self-test --experiments 1 --node-values "100" --trials 1 --csv benchmark_smoke_cpp20.csv --output benchmark_smoke_cpp20.txt
```

## Paper and citation

The manuscript source is included under `paper/`. The bundled manuscript intentionally uses explicit pending-information notices for the author block and repository URL. Replace them with the approved final manuscript before submission or archival release. Citation metadata is provided in `CITATION.cff` and should be updated with the final repository and paper records.

## License

The software is released under the MIT License. The manuscript is a separate publication artifact and is not automatically relicensed by the software license.

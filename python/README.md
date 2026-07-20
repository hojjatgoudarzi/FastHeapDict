# FastHeapDict for Python

FastHeapDict is an indexed binary min-heap that supports inserting a key, updating its priority, and removing the minimum-priority item.

## Requirements

- Python 3.10 or newer

## Install from PyPI

After the package is published:

```bash
python -m pip install fastheapdict
```

## Install from this repository

Run these commands from the `python/` directory:

```bash
python -m venv .venv
source .venv/bin/activate
python -m pip install --upgrade pip
python -m pip install .
```

On Windows PowerShell, activate the environment with:

```powershell
.\.venv\Scripts\Activate.ps1
```

For tests and benchmarks:

```bash
python -m pip install ".[test,benchmark]"
```

## Basic API

```python
from fastheapdict import FastHeapDict

queue = FastHeapDict()
queue["a"] = 5
queue["b"] = 2
queue.decrease_key("a", 1)

print(len(queue))       # 2
print(queue.popitem())  # ('a', 1)
print(queue.popitem())  # ('b', 2)
```

Supported operations:

- `queue[key] = priority` inserts a new key or updates an existing key.
- `queue.decrease_key(key, priority)` inserts or updates a key; the name reflects its intended Dijkstra use.
- `queue.popitem()` removes and returns `(key, minimum_priority)`.
- `len(queue)` returns the number of active items.
- `bool(queue)` reports whether the queue is non-empty.

Calling `popitem()` on an empty queue raises `KeyError`.

## Run the example

From `python/` after installation:

```bash
python examples/basic_usage.py
```

## Run tests

```bash
python -m pytest
```

## Run the randomized correctness suite

```bash
python -m fastheapdict \
  --self-test \
  --experiments 1 \
  --node-values "100" \
  --trials 1 \
  --csv ../benchmark_smoke_python.csv
```

## Run all benchmark experiments

From the `python/` directory:

```bash
python -m fastheapdict \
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
  --csv ../benchmarks/python/csv/benchmark_results_python_new.csv \
  2>&1 | tee ../benchmarks/python/csv/benchmark_output_python_new.txt
```

The installed console command is equivalent:

```bash
fastheapdict-benchmark --help
```

A complete explanation of every benchmark command and plotting command is in [`../docs/RUNNING_BENCHMARKS.md`](../docs/RUNNING_BENCHMARKS.md).

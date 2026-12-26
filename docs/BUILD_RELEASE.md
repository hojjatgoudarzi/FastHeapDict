# Build and release

## Local development

Requirements: a C++20-capable compiler and CMake 3.20 or later. Python builds require CPython 3.11 or later and a suitable toolchain. The build backend installs pybind11 and scikit-build-core; there is no runtime Python dependency.

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel 2
ctest --test-dir build -C Release --output-on-failure
cmake --install build --config Release --prefix local-install
```

Consumer CMake:

```cmake
find_package(FastHeapDict 2 CONFIG REQUIRED)
target_link_libraries(my_program PRIVATE FastHeapDict::fastheapdict)
```

Provide the installation prefix with -DCMAKE_PREFIX_PATH=/path/to/local-install when configuring the consumer. The C++ library is header-only; the Python extension is compiled native code.

```bash
python -m venv .venv
source .venv/bin/activate
python -m pip install --upgrade pip
python -m pip install build pytest twine
python -m build
python -m twine check --strict dist/*
python -m pip install dist/*.whl
python -m pytest -q tests/python
```

On Windows use PowerShell's .venv/Scripts/Activate.ps1, and select the wheel path explicitly rather than assuming shell glob expansion.

## Lambda validation with Conda

On Linux with Miniconda, a working C++20 compiler, CMake and Python 3 on PATH:

```bash
bash run_local_checks.sh
```

The script creates the named Conda environment `fastheapdict` with Python 3.12 and pip if it does not already exist. If it exists, the script reuses it after checking the Python version; an incompatible environment is not replaced. Commands run through `conda run`, leaving the caller's active environment unchanged. Build tools, tests and the locally built wheel are installed only in the validation environment. Each invocation writes its outputs to a new `build/local-release-conda/run.*/dist/` directory, printed at completion.

After validation, remove the environment when it is no longer needed:

```bash
conda env remove -n fastheapdict -y
```

If the environment is currently active, deactivate it first. Removing the environment does not delete the project or build output. Conda is only required by this Lambda validation script; users and CI can install the package using normal Python tooling, as above.

## Release CI

The workflow builds and tests standard CPython 3.11–3.14 wheels for:

| Platform | Architectures |
|---|---|
| Linux manylinux_2_28 | x86_64, aarch64 |
| Windows | AMD64 |
| macOS 14+ | x86_64, arm64 |

These are intended targets, not claims of already completed wheel builds. Free-threaded Python, PyPy, musllinux, Windows ARM64 and other architectures are outside this matrix. The local Linux wheel is for development only; publish the audited manylinux wheels rather than a host-specific linux_x86_64 wheel. GitHub Actions artifacts include the independently built source distribution. The tests run with an installed wheel and with the source distribution. There is no automatic upload to PyPI.

## Update the existing repository

Use the existing local clone; no new Git repository or clone is required. Start with a clean working tree on the intended release branch and verify the remote is the FastHeapDict repository. Preserve the existing .git directory, log, releases and tags. Record the pre-update commit and, if appropriate, create a non-overwriting archival tag such as v1-before-2.0.0. Do not force-push or delete historical releases.

Replace only the source tree with this reviewed 2.0.0 tree, excluding build directories, cached files, local environments, experiment data, and distribution artifacts. Review the staged Git diff. Commit and push normally to the existing default branch (or use a review branch if required by branch protection). The workflow runs for pushes to main or master and for pull requests.

## Release checklist

1. Confirm the native tests, installed-wheel Python tests (including all 12 tutorial examples), and source distribution tests passed for the exact release commit on GitHub Actions.
2. Download the five architecture-specific wheel artifact groups and the source distribution from that successful run. Confirm 20 target wheels and exactly one source archive. Inspect package version, native ABI tags and metadata; run twine check --strict on every file. Do not publish the host-specific linux_x86_64 development wheel.
3. Preserve the experiment archive separately and create the v2.0.0 Git tag at the exact verified commit. Versioned README links target that tag.
4. Confirm the name and version are available on PyPI. Optionally verify a distribution on TestPyPI. Publish 2.0.0 only after author approval using PyPI Trusted Publishing configured for a protected release workflow or twine with a scoped project credential held securely. Never include credentials in the repository.
5. Verify a clean install from PyPI with python -m pip install fastheapdict==2.0.0, import the package, and run representative examples.

No pre-release publication is required. The local build and GitHub Actions are verification steps; neither workflow automatically uploads to PyPI. Published distribution filenames cannot be reused.

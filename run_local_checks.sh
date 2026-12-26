#!/usr/bin/env bash
# Author = Hojjat T. Goudarzi
set -euo pipefail
cd -- "$(dirname -- "${BASH_SOURCE[0]}")"
ROOT=$PWD
CONDA=${CONDA_EXE:-conda}
ENV_NAME=fastheapdict
OUTPUT_ROOT=${FHD_BUILD_DIR:-"$ROOT/build/local-release-conda"}

if ! command -v "$CONDA" >/dev/null 2>&1; then
    printf 'Conda is required. Activate Miniconda or add conda to PATH.\n' >&2
    exit 1
fi

# Keep the active environment untouched; run each command in fastheapdict.
ENV_LIST=$("$CONDA" env list --json)
ENV_STATE=$(printf '%s' "$ENV_LIST" | python3 -c '
import json
import os
import sys

envs = json.load(sys.stdin)["envs"]
name = sys.argv[1]
print("present" if any(os.path.basename(os.path.normpath(p)) == name for p in envs) else "missing")
' "$ENV_NAME")

if [[ "$ENV_STATE" == missing ]]; then
    "$CONDA" create --name "$ENV_NAME" python=3.12 pip --yes
fi

RUN=("$CONDA" run --no-capture-output --name "$ENV_NAME")
unset PYTHONPATH PYTHONHOME
export PYTHONNOUSERSITE=1
export CMAKE_BUILD_PARALLEL_LEVEL=${CMAKE_BUILD_PARALLEL_LEVEL:-2}
"${RUN[@]}" python -c '
import sys
if sys.version_info[:2] != (3, 12):
    raise SystemExit("The fastheapdict environment must use Python 3.12. Existing environments are not replaced automatically.")
print("Validation Python:", sys.executable)
'

# Use a fresh build directory so previous wheels cannot enter this validation run.
mkdir -p "$OUTPUT_ROOT"
OUTPUT_ROOT=$(cd "$OUTPUT_ROOT" && pwd)
BUILD=$(mktemp -d "$OUTPUT_ROOT/run.XXXXXXXX")
"${RUN[@]}" python -m pip install --no-user --upgrade pip
"${RUN[@]}" python -m pip install --no-user build pytest twine
"${RUN[@]}" cmake -S "$ROOT" -B "$BUILD/native" -DCMAKE_BUILD_TYPE=Release
"${RUN[@]}" cmake --build "$BUILD/native" --config Release --parallel 2
"${RUN[@]}" ctest --test-dir "$BUILD/native" -C Release --output-on-failure
mkdir -p "$BUILD/dist"
"${RUN[@]}" python -m build "$ROOT" --outdir "$BUILD/dist"
"${RUN[@]}" python -m twine check --strict "$BUILD/dist/"*.whl "$BUILD/dist/"*.tar.gz
"${RUN[@]}" python -m pip install --no-user --force-reinstall --no-deps "$BUILD/dist/"*.whl
(
    cd "$BUILD"
    PYTHONDONTWRITEBYTECODE=1 PYTEST_DISABLE_PLUGIN_AUTOLOAD=1 "${RUN[@]}" python -m pytest -q -p no:cacheprovider "$ROOT/tests/python"
    "${RUN[@]}" python "$ROOT/examples/quickstart.py"
    "${RUN[@]}" python -c "import fastheapdict, fastheapdict._core; print(fastheapdict.__version__, fastheapdict._core.__file__)"
)
sha256sum "$BUILD/dist/"*.whl "$BUILD/dist/"*.tar.gz
printf 'Release verified locally. Artifacts: %s\n' "$BUILD/dist"
printf 'Conda environment retained: %s\n' "$ENV_NAME"
printf 'To remove it later: conda env remove -n %s -y\n' "$ENV_NAME"

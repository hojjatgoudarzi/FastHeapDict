# Author = Hojjat T. Goudarzi

from importlib.metadata import version
from pathlib import Path
import runpy

import fastheapdict
import pytest

ROOT = Path(__file__).resolve().parents[2]
EXAMPLES = sorted((ROOT / "examples" / "python").glob("*.py"))


@pytest.mark.parametrize("example", EXAMPLES, ids=lambda p: p.stem)
def test_documented_example(example):
    runpy.run_path(str(example), run_name="__main__")


def test_readme_example_parity():
    readme = (ROOT / "README.md").read_text(encoding="utf-8")
    assert len(EXAMPLES) == 12
    for example in EXAMPLES:
        snippet = example.read_text(encoding="utf-8").split("\n", 1)[1].strip()
        assert f"```python\n{snippet}\n```" in readme, example.name


def test_release_version():
    assert fastheapdict.__version__ == version("fastheapdict") == "2.0.0"

# Release Checklist

## Before the first public GitHub push

- [ ] Choose the final GitHub owner and repository name.
- [ ] Replace `<your-username>` in the clone example after the repository exists.
- [ ] Confirm that the manuscript pending-information notices are intentional for this initial repository state.
- [ ] Confirm the final software version in `python/pyproject.toml`, `python/src/fastheapdict/__init__.py`, `cpp20/CMakeLists.txt`, `CHANGELOG.md`, and `CITATION.cff`.
- [ ] Confirm that the PyPI project name `fastheapdict` is available.
- [ ] Run the commands in `docs/RUNNING_BENCHMARKS.md` on the intended release system.
- [ ] Run Python tests and package build.
- [ ] Run the C++20 Release build and CTest.
- [ ] Verify that no generated build, cache, or secret files are staged.

## Before the archival software release and paper submission

- [ ] Replace the manuscript pending-information notices with the approved author list, affiliations, email addresses, and repository URL.
- [ ] Update `CITATION.cff` with the final repository URL and paper identifiers.
- [ ] Compile the final manuscript in Overleaf or a complete TeX Live installation and inspect the PDF.
- [ ] Create the Git tag and GitHub release.
- [ ] Publish the Python distributions to TestPyPI, test installation, then publish to PyPI.
- [ ] Update citation metadata after the GitHub and arXiv records are final.

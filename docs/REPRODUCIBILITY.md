# Research provenance

The release library uses the frozen default queue from the FastHeapDict V2 experiment protocol: the 8-ary eager-registry implementation with linear probing for the hash variant, and explicit dense indexing. The five native graph implementations, graph representations and file loaders originate from the frozen experiment source. The defaults were not retuned for packaging.

| Research artifact | SHA256 |
|---|---|
| FastHeapDict_V2_Research_Checkpoint_12.zip | a627b0ccf6dbc6e31d6aa1973cfebd5359144a82699521c916c747a6fa456b33 |
| FastHeapDict_V2_Publication_Evidence.zip | 1171a09caa9ad62e5bbfef6dcee616f410872f4602d2be5fe9bb89465797304b |

The embedded CP12 source in the publication evidence archive was independently checked against the separately recovered CP12 archive; SHA256 matched. The frozen source is located at frozen_checkpoint11/ inside CP12. The original header digests are retained in frozen_headers.sha256. The queue kernel, graph representations and search algorithms are byte-identical; fastheapdict.hpp differs only in the version string. The release graph_loaders.hpp has a macOS portability change confined to validation of the MovingAI scenario reference-length token (C-locale decimal conversion instead of the unavailable floating-point from_chars overload). It retains the original token as text and does not alter the graph, weights, query endpoints or path-cost oracle. Linux and Windows retain the original from_chars conversion. The frozen research loader and evidence remain unchanged. The stable release also adds API documentation and executable examples; the bindings are unchanged. The new search.hpp and Python bindings route to the measured algorithms; they are not new benchmark workers.

The source repository intentionally does not contain downloaded datasets, competitor implementations, the experiment results, or large reproduction artifacts. Preserve these separately with the paper's archived experiment package. Version 1 remains a historical reference, not the public default.

The research timing evidence is native C++20; the CPython API adds language-boundary and conversion costs. No Python speedup claim follows from those timings. Local release validation checks correctness and packaging, not performance or cross-platform equivalence of timings.

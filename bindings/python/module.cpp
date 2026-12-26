// Author = Hojjat T. Goudarzi
#include <pybind11/pybind11.h>
#include <fastheapdict/fastheapdict.hpp>
namespace py = pybind11;
void bind_queues(py::module_&);
void bind_search(py::module_&);

PYBIND11_MODULE(_core, m) {
    m.doc() = "Native C++20 FastHeapDict";
    m.attr("__version__") = fastheapdict::version;
    bind_queues(m);
    bind_search(m);
}

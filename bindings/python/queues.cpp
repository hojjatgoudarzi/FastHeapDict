// Author = Hojjat T. Goudarzi
#include <pybind11/pybind11.h>
#include <pybind11/stl.h>
#include <fastheapdict/fastheapdict.hpp>
#include <memory>
#include <string>

namespace py = pybind11;
namespace fhd = fastheapdict;

template<class Q, class K, class P, bool Dense = false>
void bind_queue(py::module_& m, const char* name) {
    py::class_<Q> c(m, name);
    if constexpr (Dense) {
        c.def(py::init([](std::size_t universe, std::size_t capacity) {
            auto q = std::make_unique<Q>(universe);
            if (capacity) q->reserve(capacity);
            return q;
        }), py::arg("universe"), py::arg("capacity") = 0);
    } else {
        c.def(py::init([](std::size_t capacity) {
            auto q = std::make_unique<Q>();
            if (capacity) q->reserve(capacity);
            return q;
        }), py::arg("capacity") = 0);
    }
    c.def("insert", [](Q& q, K k, P p) { return q.insert(std::move(k), p); }, py::arg("key"), py::arg("priority"))
     .def("insert_or_assign", [](Q& q, K k, P p) { return q.insert_or_assign(std::move(k), p); }, py::arg("key"), py::arg("priority"))
     .def("update", [](Q& q, const K& k, P p) {
         if (!q.contains(k)) throw py::key_error("key not present");
         q.update(k, p);
     })
     .def("decrease_key", [](Q& q, const K& k, P p) {
         if (!q.contains(k)) throw py::key_error("key not present");
         q.decrease_key(k, p);
     })
     .def("increase_key", [](Q& q, const K& k, P p) {
         if (!q.contains(k)) throw py::key_error("key not present");
         q.increase_key(k, p);
     })
     .def("erase", &Q::erase)
     .def("contains", &Q::contains)
     .def("priority", [](const Q& q, const K& k) -> P {
         if (!q.contains(k)) throw py::key_error("key not present");
         return q.priority(k);
     })
     .def("try_priority", &Q::try_priority)
     .def("peek", &Q::peek)
     .def("pop", &Q::pop)
     .def("try_peek", &Q::try_peek)
     .def("try_pop", &Q::try_pop)
     .def("reserve", &Q::reserve)
     .def("clear", &Q::clear)
     .def("trim_capacity", &Q::trim_capacity)
     .def("shrink_to_fit", &Q::shrink_to_fit)
     .def("trim_if_sparse", &Q::trim_if_sparse)
     .def("clear_and_release", &Q::clear_and_release)
     .def("check_invariants", &Q::check_invariants)
     .def_property_readonly("vector_bytes", &Q::vector_bytes)
     .def("__len__", &Q::size)
     .def("__bool__", [](const Q& q) { return !q.empty(); })
     .def("__contains__", &Q::contains)
     .def("__getitem__", [](const Q& q, const K& k) -> P {
         if (!q.contains(k)) throw py::key_error("key not present");
         return q.priority(k);
     })
     .def("__setitem__", [](Q& q, K k, P p) { q.insert_or_assign(std::move(k), p); })
     .def("__delitem__", [](Q& q, const K& k) {
         if (!q.erase(k)) throw py::key_error("key not present");
     });
}

void bind_queues(py::module_& m) {
    bind_queue<fhd::FastHeapDict<std::int64_t, double>, std::int64_t, double>(m, "IntFloatQueue");
    bind_queue<fhd::FastHeapDict<std::int64_t, std::int64_t>, std::int64_t, std::int64_t>(m, "IntIntQueue");
    bind_queue<fhd::FastHeapDict<std::string, double>, std::string, double>(m, "StringFloatQueue");
    bind_queue<fhd::FastHeapDict<std::string, std::int64_t>, std::string, std::int64_t>(m, "StringIntQueue");
    bind_queue<fhd::DenseFastHeapDict<std::uint32_t, double>, std::uint32_t, double, true>(m, "DenseFloatQueue");
    bind_queue<fhd::DenseFastHeapDict<std::uint32_t, std::int64_t>, std::uint32_t, std::int64_t, true>(m, "DenseIntQueue");
}

# Author = Hojjat T. Goudarzi
cmake_minimum_required(VERSION 3.20)
project(FastHeapDict VERSION 2.0.0 LANGUAGES CXX)
include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

option(FASTHEAPDICT_BUILD_PYTHON "Build the CPython extension" OFF)
option(FASTHEAPDICT_INSTALL_CPP "Install the C++ headers and target" ON)
option(FASTHEAPDICT_BUILD_TESTS "Build the native tests" ON)

add_library(fastheapdict INTERFACE)
add_library(FastHeapDict::fastheapdict ALIAS fastheapdict)
target_compile_features(fastheapdict INTERFACE cxx_std_20)
target_include_directories(fastheapdict INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)

if(FASTHEAPDICT_INSTALL_CPP)
    install(DIRECTORY include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
    install(TARGETS fastheapdict EXPORT FastHeapDictTargets)
    set(config_dir "${CMAKE_INSTALL_LIBDIR}/cmake/FastHeapDict")
    install(EXPORT FastHeapDictTargets NAMESPACE FastHeapDict:: DESTINATION "${config_dir}")
    configure_package_config_file(cmake/FastHeapDictConfig.cmake.in
        "${CMAKE_CURRENT_BINARY_DIR}/FastHeapDictConfig.cmake"
        INSTALL_DESTINATION "${config_dir}")
    write_basic_package_version_file("${CMAKE_CURRENT_BINARY_DIR}/FastHeapDictConfigVersion.cmake"
        VERSION ${PROJECT_VERSION} COMPATIBILITY SameMajorVersion ARCH_INDEPENDENT)
    install(FILES "${CMAKE_CURRENT_BINARY_DIR}/FastHeapDictConfig.cmake"
        "${CMAKE_CURRENT_BINARY_DIR}/FastHeapDictConfigVersion.cmake" DESTINATION "${config_dir}")
endif()

if(FASTHEAPDICT_BUILD_PYTHON)
    set(PYBIND11_FINDPYTHON ON)
    find_package(Python COMPONENTS Interpreter Development.Module REQUIRED)
    find_package(pybind11 CONFIG REQUIRED)
    pybind11_add_module(_core MODULE NO_EXTRAS bindings/python/module.cpp
        bindings/python/queues.cpp bindings/python/search.cpp)
    target_link_libraries(_core PRIVATE FastHeapDict::fastheapdict)
    if(MSVC)
        target_compile_options(_core PRIVATE /bigobj)
    endif()
    install(TARGETS _core LIBRARY DESTINATION fastheapdict RUNTIME DESTINATION fastheapdict)
endif()

if(FASTHEAPDICT_BUILD_TESTS)
    enable_testing()
    foreach(name IN ITEMS public_api eager_registry dataset_loaders search_api)
        add_executable(test_${name} tests/cpp/test_${name}.cpp)
        target_link_libraries(test_${name} PRIVATE FastHeapDict::fastheapdict)
        if(name STREQUAL "dataset_loaders")
            add_test(NAME ${name} COMMAND test_${name} "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures")
        else()
            add_test(NAME ${name} COMMAND test_${name})
        endif()
    endforeach()
endif()

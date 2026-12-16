cmake_minimum_required(VERSION 3.20)
project(ImagingCytometryToolsGUI VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

option(ICT_BUILD_GUI   "Build the Qt6 Widgets GUI"          ON)
option(ICT_BUILD_TESTS "Build core unit tests"               ON)
option(ICT_WITH_ONNX   "Enable ONNX Runtime segmentation"    ON)
option(ICT_WITH_TIFF   "Enable TIFF image IO via libtiff"    ON)

add_subdirectory(src/core)

if(ICT_BUILD_GUI)
    add_subdirectory(src/gui)
endif()

if(ICT_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

add_library(ictcore STATIC
    csv.cpp
    image.cpp
    compensation.cpp
    tiling.cpp
    segmentation.cpp
    neighborhood.cpp
    subcellular.cpp
    phenotyping.cpp
    clustering.cpp
    galleries.cpp
    pipeline.cpp
)
target_include_directories(ictcore PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(ictcore PUBLIC cxx_std_17)

if(ICT_WITH_TIFF)
    find_package(TIFF QUIET)
    if(TIFF_FOUND)
        target_compile_definitions(ictcore PUBLIC ICT_WITH_TIFF=1)
        target_link_libraries(ictcore PUBLIC TIFF::TIFF)
    else()
        message(WARNING "libtiff not found - TIFF IO disabled, PNG/raw only")
    endif()
endif()

if(ICT_WITH_ONNX)
    find_path(ONNXRUNTIME_INCLUDE_DIR onnxruntime_cxx_api.h
        PATHS $ENV{ONNXRUNTIME_ROOT}/include /usr/local/include /opt/onnxruntime/include)
    find_library(ONNXRUNTIME_LIB onnxruntime
        PATHS $ENV{ONNXRUNTIME_ROOT}/lib /usr/local/lib /opt/onnxruntime/lib)
    if(ONNXRUNTIME_INCLUDE_DIR AND ONNXRUNTIME_LIB)
        target_compile_definitions(ictcore PUBLIC ICT_WITH_ONNX=1)
        target_include_directories(ictcore PUBLIC ${ONNXRUNTIME_INCLUDE_DIR})
        target_link_libraries(ictcore PUBLIC ${ONNXRUNTIME_LIB})
    else()
        message(WARNING "ONNX Runtime not found - segmentation runs in 'external mask' mode only")
    endif()
endif()

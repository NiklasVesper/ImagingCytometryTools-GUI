find_package(Qt6 REQUIRED COMPONENTS Widgets)

add_executable(ict-gui
    main.cpp
    MainWindow.cpp
    PipelineWorker.cpp
    pages/PreprocessingPage.cpp
    pages/SegmentationPage.cpp
    pages/PostprocessingPage.cpp
)
target_link_libraries(ict-gui PRIVATE ictcore Qt6::Widgets)

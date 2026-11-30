cmake_minimum_required(VERSION 3.21)

project(ShapeEditor VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# MOC нужен холсту и окну: у обоих есть Q_OBJECT.
set(CMAKE_AUTOMOC ON)
set(CMAKE_INCLUDE_CURRENT_DIR ON)

find_package(Qt6 6.2 REQUIRED COMPONENTS Widgets)

qt_add_executable(ShapeEditor
    main.cpp
    shape.h
    drawingcanvas.h
    drawingcanvas.cpp
    mainwindow.h
    mainwindow.cpp
)

target_include_directories(ShapeEditor PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_BINARY_DIR}
)

target_link_libraries(ShapeEditor PRIVATE Qt6::Widgets)

# Чистая сборка без предупреждений — требование ЛР6.
if(MSVC)
    target_compile_options(ShapeEditor PRIVATE /W4)
else()
    target_compile_options(ShapeEditor PRIVATE -Wall -Wextra)
endif()

set_target_properties(ShapeEditor PROPERTIES
    WIN32_EXECUTABLE FALSE
    MACOSX_BUNDLE FALSE
)

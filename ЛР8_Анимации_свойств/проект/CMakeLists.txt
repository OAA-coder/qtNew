cmake_minimum_required(VERSION 3.21)

project(AnimationDemo VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# MOC регистрирует Q_PROPERTY спиннера и слоты окна.
set(CMAKE_AUTOMOC ON)
set(CMAKE_INCLUDE_CURRENT_DIR ON)

find_package(Qt6 6.2 REQUIRED COMPONENTS Widgets)

qt_add_executable(AnimationDemo
    main.cpp
    spinner.h
    spinner.cpp
    overlays.h
    overlays.cpp
    mainwindow.h
    mainwindow.cpp
)

target_include_directories(AnimationDemo PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_BINARY_DIR}
)

target_link_libraries(AnimationDemo PRIVATE Qt6::Widgets)

if(MSVC)
    target_compile_options(AnimationDemo PRIVATE /W4)
else()
    target_compile_options(AnimationDemo PRIVATE -Wall -Wextra)
endif()

set_target_properties(AnimationDemo PROPERTIES
    WIN32_EXECUTABLE FALSE
    MACOSX_BUNDLE FALSE
)

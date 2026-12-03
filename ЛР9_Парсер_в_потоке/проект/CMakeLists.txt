cmake_minimum_required(VERSION 3.21)

project(FileParserDemo VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_AUTOMOC ON)
set(CMAKE_INCLUDE_CURRENT_DIR ON)

# Concurrent нужен для QtConcurrent::run — третьего подхода к многопоточности.
find_package(Qt6 6.2 REQUIRED COMPONENTS Widgets Concurrent)

qt_add_executable(FileParserDemo
    main.cpp
    fileparser.h
    fileparser.cpp
    mainwindow.h
    mainwindow.cpp
)

target_include_directories(FileParserDemo PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_BINARY_DIR}
)

target_link_libraries(FileParserDemo PRIVATE Qt6::Widgets Qt6::Concurrent)

if(MSVC)
    target_compile_options(FileParserDemo PRIVATE /W4)
else()
    target_compile_options(FileParserDemo PRIVATE -Wall -Wextra)
endif()

set_target_properties(FileParserDemo PROPERTIES
    WIN32_EXECUTABLE FALSE
    MACOSX_BUNDLE FALSE
)

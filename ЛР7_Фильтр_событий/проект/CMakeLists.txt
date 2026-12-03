cmake_minimum_required(VERSION 3.21)

project(EventFilterDemo VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# MOC обязателен: у фильтров есть Q_OBJECT из-за собственных сигналов,
# у окна — из-за слотов и Q_OBJECT-соединений.
set(CMAKE_AUTOMOC ON)
set(CMAKE_INCLUDE_CURRENT_DIR ON)

find_package(Qt6 6.2 REQUIRED COMPONENTS Widgets)

qt_add_executable(EventFilterDemo
    main.cpp
    digitfilter.h
    digitfilter.cpp
    hotkeyfilter.h
    hotkeyfilter.cpp
    mainwindow.h
    mainwindow.cpp
)

target_include_directories(EventFilterDemo PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_BINARY_DIR}
)

target_link_libraries(EventFilterDemo PRIVATE Qt6::Widgets)

if(MSVC)
    target_compile_options(EventFilterDemo PRIVATE /W4)
else()
    target_compile_options(EventFilterDemo PRIVATE -Wall -Wextra)
endif()

set_target_properties(EventFilterDemo PROPERTIES
    WIN32_EXECUTABLE FALSE
    MACOSX_BUNDLE FALSE
)

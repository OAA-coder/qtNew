cmake_minimum_required(VERSION 3.21)

project(ShoppingList VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# AUTOMOC — чтобы CMake сам собрал moc для MainWindow (у делегата Q_OBJECT нет).
set(CMAKE_AUTOMOC ON)

find_package(Qt6 6.5 REQUIRED COMPONENTS Widgets)

add_executable(ShoppingList
    main.cpp
    mainwindow.h
    mainwindow.cpp
    purchase_delegate.h
    purchase_delegate.cpp
)

target_link_libraries(ShoppingList PRIVATE Qt6::Widgets)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(ShoppingList PRIVATE -Wall -Wextra)
endif()

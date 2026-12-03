cmake_minimum_required(VERSION 3.21)

project(PhoneBook VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_AUTOMOC ON)
set(CMAKE_INCLUDE_CURRENT_DIR ON)

# Модуль Sql обязателен: без него классы работы с базой недоступны
# ни на этапе компиляции, ни при запуске.
find_package(Qt6 6.2 REQUIRED COMPONENTS Widgets Sql)

qt_add_executable(PhoneBook
    main.cpp
    database.h
    database.cpp
    mainwindow.h
    mainwindow.cpp
)

target_include_directories(PhoneBook PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_BINARY_DIR}
)

target_link_libraries(PhoneBook PRIVATE Qt6::Widgets Qt6::Sql)

if(MSVC)
    target_compile_options(PhoneBook PRIVATE /W4)
else()
    target_compile_options(PhoneBook PRIVATE -Wall -Wextra)
endif()

set_target_properties(PhoneBook PROPERTIES
    WIN32_EXECUTABLE FALSE
    MACOSX_BUNDLE FALSE
)

cmake_minimum_required(VERSION 3.21)
project(FinanceTracker VERSION 11.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Widgets Concurrent Sql)

add_executable(FinanceTracker
    main.cpp
    mainwindow.cpp
    mainwindow.h
    amountfilter.cpp
    amountfilter.h
    csvimportworker.cpp
    csvimportworker.h
    database.cpp
    database.h
    sqldialog.cpp
    sqldialog.h
    projectstorage.cpp
    projectstorage.h
    reportsdialog.cpp
    reportsdialog.h
    spinnerwidget.cpp
    spinnerwidget.h
    overlays.cpp
    overlays.h
    hotkeyfilter.cpp
    hotkeyfilter.h
    transactionmodel.cpp
    transactionmodel.h
    transactionfilterproxy.cpp
    transactionfilterproxy.h
    transactiondelegate.cpp
    transactiondelegate.h
    expensechartwidget.cpp
    expensechartwidget.h
    objecttreedialog.cpp
    objecttreedialog.h
    expense.h
    format.h
)

target_link_libraries(FinanceTracker PRIVATE Qt6::Core Qt6::Widgets Qt6::Concurrent Qt6::Sql)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(FinanceTracker PRIVATE -Wall -Wextra -Wpedantic)
elseif(MSVC)
    target_compile_options(FinanceTracker PRIVATE /W4)
endif()

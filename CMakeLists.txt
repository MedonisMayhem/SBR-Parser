cmake_minimum_required(VERSION 3.16)
project(SBR-Parser VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt5 COMPONENTS Core Widgets Charts REQUIRED)

add_subdirectory(thirdparty/QXlsx)

set(PROJECT_SOURCES
    src/main.cpp
    src/mainwindow.cpp
    src/mainwindow.h
    src/budgetprocessor.cpp
    src/budgetprocessor.h
    src/mainwindow.ui
)

if(WIN32)
    set(PROJECT_SOURCES ${PROJECT_SOURCES} src/app.rc)
endif()

add_executable(SBR-Parser ${PROJECT_SOURCES})

# Проверяем, какой компилятор используется
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" OR CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
    # Для MinGW / GCC / Clang:
    # -Os: оптимизация под размер
    # -s или -Wl,-s: полное удаление таблицы символов и отладочной информации из .exe
    target_compile_options(SBR-Parser PRIVATE -Os)
    target_link_options(SBR-Parser PRIVATE -Wl,-s)

elseif(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    # Для MSVC (Visual Studio):
    # /O1: оптимизация под минимальный размер
    # /Gw: оптимизация данных на уровне линкера
    target_compile_options(SBR-Parser PRIVATE /O1)
    target_link_options(SBR-Parser PRIVATE /OPT:REF /OPT:ICF) # Удаление дубликатов и мертвого кода
endif()

target_link_libraries(SBR-Parser PRIVATE
    Qt5::Core
    Qt5::Widgets
    Qt5::Charts
    QXlsx::QXlsx
)

target_include_directories(SBR-Parser PRIVATE src)

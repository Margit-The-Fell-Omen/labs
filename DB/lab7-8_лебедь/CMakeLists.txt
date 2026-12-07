cmake_minimum_required(VERSION 3.20)
project(TaxAdministration LANGUAGES CXX RC)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(SOURCES
    src/main.cpp
    src/app.cpp
    src/util.cpp
    src/db.cpp
    src/xlsx.cpp
    src/catalog.cpp
    src/business.cpp
    src/ui.cpp
    src/dialogs.cpp
    src/pages.cpp
    src/selftest.cpp
)

add_executable(TaxAdmin WIN32 ${SOURCES} resources/app.rc)
target_include_directories(TaxAdmin PRIVATE src resources)
target_compile_definitions(TaxAdmin PRIVATE
    UNICODE
    _UNICODE
    WIN32_LEAN_AND_MEAN
    NOMINMAX
    _WIN32_WINNT=0x0601
)
target_link_libraries(TaxAdmin PRIVATE
    comctl32
    comdlg32
    gdi32
    user32
    shell32
    ole32
    uuid
    uxtheme
)

if(MINGW)
    # Полностью статическая компоновка среды выполнения MinGW: exe не должен
    # требовать libmcfgthread/libgcc/libstdc++/libwinpthread рядом с собой.
    target_link_options(TaxAdmin PRIVATE -static)
endif()

if(MSVC)
    # Аналогично для MSVC: статический CRT, чтобы exe был самодостаточным.
    set_property(TARGET TaxAdmin PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded")
endif()

set_target_properties(TaxAdmin PROPERTIES OUTPUT_NAME "TaxAdmin")

install(TARGETS TaxAdmin RUNTIME DESTINATION .)

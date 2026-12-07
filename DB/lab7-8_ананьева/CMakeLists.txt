cmake_minimum_required(VERSION 3.21)

project(video_rental_admin VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets Sql)

qt_standard_project_setup()

qt_add_executable(video_rental_admin
    src/main.cpp
    src/mainwindow.cpp
    src/mainwindow.h
    src/database.cpp
    src/database.h
    src/querycatalog.cpp
    src/querycatalog.h
    src/rentalpage.cpp
    src/rentalpage.h
    src/rentalservice.cpp
    src/rentalservice.h
    src/xlsxwriter.cpp
    src/xlsxwriter.h
    resources/app.qrc
)

target_link_libraries(video_rental_admin PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::Sql
)

target_compile_options(video_rental_admin PRIVATE
    -Wall
    -Wextra
    -Wpedantic
)

set_target_properties(video_rental_admin PROPERTIES
    OUTPUT_NAME "video_rental"
    WIN32_EXECUTABLE TRUE
    MACOSX_BUNDLE FALSE
)

install(TARGETS video_rental_admin
    RUNTIME DESTINATION bin
)

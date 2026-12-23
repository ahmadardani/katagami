cmake_minimum_required(VERSION 3.16)

project(katagami VERSION 0.2.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets)

set(PROJECT_SOURCES
    main.cpp
    parser.h
    parser.cpp
    thememanager.h
    thememanager.cpp
    editorbox.h
    editorbox.cpp
    alignview.h
    alignview.cpp
    aligndialog.h
    aligndialog.cpp
    splitviewdialog.h
    splitviewdialog.cpp
    selectivereplacedialog.h
    selectivereplacedialog.cpp
    settingsdialog.h
    settingsdialog.cpp
    mainwindow.h
    mainwindow.cpp
    resources.qrc
)

if(WIN32)
    list(APPEND PROJECT_SOURCES katagami.rc)
endif()

add_executable(katagami ${PROJECT_SOURCES})

target_link_libraries(katagami PRIVATE Qt6::Widgets)

set_target_properties(katagami PROPERTIES
    WIN32_EXECUTABLE TRUE
    MACOSX_BUNDLE TRUE
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}
)

if(MSVC)
    target_compile_options(katagami PRIVATE /utf-8 /W4)
else()
    target_compile_options(katagami PRIVATE -Wall -Wextra -Wpedantic)
endif()

include(GNUInstallDirs)
install(TARGETS katagami
    BUNDLE DESTINATION .
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

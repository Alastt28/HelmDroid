cmake_minimum_required(VERSION 3.16)
project(HelmDroid LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets)

qt_add_executable(HelmDroid
    src/main.cpp
    src/mainwindow.cpp
    src/mainwindow.h
    src/binaryworker.cpp
    src/binaryworker.h
    src/appsmodel.cpp
    src/appsmodel.h
    src/appsproxymodel.cpp
    src/appsproxymodel.h
    src/appinfo.h
    src/form.ui
)

target_include_directories(HelmDroid PRIVATE src)

target_link_libraries(HelmDroid PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
)

set_target_properties(HelmDroid PROPERTIES
    MACOSX_BUNDLE TRUE
    WIN32_EXECUTABLE TRUE
)

option(USE_SYSTEM_MINIZ "Use system miniz library instead of vendored sources" OFF)

if(USE_SYSTEM_MINIZ)
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(MINIZ REQUIRED IMPORTED_TARGET miniz)
    target_link_libraries(HelmDroid PRIVATE PkgConfig::MINIZ)
else()
    target_sources(HelmDroid PRIVATE
        miniz/miniz.c
        miniz/miniz.h
    )
    target_include_directories(HelmDroid PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/miniz
    )
endif()
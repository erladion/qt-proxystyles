cmake_minimum_required(VERSION 3.16)

project(LumenStyle VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

set(LUMENSTYLE_QT_MAJOR_VERSION "" CACHE STRING "Qt major version to use (5 or 6); empty picks Qt6, then Qt5")

if(LUMENSTYLE_QT_MAJOR_VERSION)
  set(QT_VERSION_MAJOR ${LUMENSTYLE_QT_MAJOR_VERSION})
else()
  find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Widgets)
endif()
find_package(Qt${QT_VERSION_MAJOR} 5.12 REQUIRED COMPONENTS Widgets)

add_library(lumenstyle STATIC
  src/LumenStyle.h
  src/LumenStyle.cpp
)
add_library(LumenStyle::LumenStyle ALIAS lumenstyle)
target_include_directories(lumenstyle PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(lumenstyle PUBLIC Qt${QT_VERSION_MAJOR}::Widgets)

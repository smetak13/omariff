cmake_minimum_required(VERSION 3.21)
project(omariff LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

find_package(Qt6 REQUIRED COMPONENTS
  Core
  Gui
  Qml
  Quick
  QuickControls2
  Multimedia
  Network
  DBus
  Svg
)

find_package(ZLIB REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(FLUIDSYNTH REQUIRED IMPORTED_TARGET fluidsynth)
pkg_check_modules(RUBBERBAND REQUIRED IMPORTED_TARGET rubberband)
pkg_check_modules(FFTW3 REQUIRED IMPORTED_TARGET fftw3)
pkg_check_modules(LIBZIP REQUIRED IMPORTED_TARGET libzip)

file(GLOB omariff_sources CONFIGURE_DEPENDS src/*.cpp src/*.h)
list(REMOVE_ITEM omariff_sources ${CMAKE_SOURCE_DIR}/src/main.cpp)

add_library(omariff_core STATIC ${omariff_sources})
target_include_directories(omariff_core PUBLIC src)
target_link_libraries(omariff_core PUBLIC
  Qt6::Core
  Qt6::Gui
  Qt6::Qml
  Qt6::Quick
  Qt6::QuickControls2
  Qt6::Multimedia
  Qt6::Network
  Qt6::DBus
  Qt6::Svg
  ZLIB::ZLIB
  PkgConfig::FLUIDSYNTH
  PkgConfig::RUBBERBAND
  PkgConfig::FFTW3
  PkgConfig::LIBZIP
)
target_compile_options(omariff_core PUBLIC -Wall -Wextra)

add_executable(omariff src/main.cpp src/resources.qrc)
target_link_libraries(omariff PRIVATE omariff_core)

include(GNUInstallDirs)
install(TARGETS omariff RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES share/omariff.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES share/omariff.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
install(FILES LICENSE DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/omariff)

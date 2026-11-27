cmake_minimum_required (VERSION 3.20)
project (ayatana-appindicator-keyboard VERSION "2026.11.26" LANGUAGES C)

if (CMAKE_INSTALL_PREFIX_INITIALIZED_TO_DEFAULT)
    SET (CMAKE_INSTALL_PREFIX "/usr" CACHE PATH "..." FORCE)
endif (CMAKE_INSTALL_PREFIX_INITIALIZED_TO_DEFAULT)

add_definitions ("-Wall")

if (CMAKE_BUILD_TYPE STREQUAL "Debug")
    add_definitions ("-Wextra")
    add_definitions ("-Wpedantic")
    add_definitions ("-Werror")
else ()
    set (CMAKE_BUILD_TYPE "Release")
endif ()

include (GNUInstallDirs)
find_package (PkgConfig REQUIRED)
pkg_check_modules (PROJECT REQUIRED IMPORTED_TARGET GLOBAL glib-2.0 gio-2.0 libayatana-common xkbcommon xkbregistry x11 libxklavier ayatana-appindicator-glib)
add_subdirectory (src)
add_subdirectory (data)
add_subdirectory (po)

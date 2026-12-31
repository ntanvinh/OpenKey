# VOpenKey AI for Linux. scripts/build-linux.sh builds the package with it.
cmake_minimum_required(VERSION 3.16)

# one version for every platform: the Xcode project has it (scripts/version.sh)
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/../macOS/OpenKey.xcodeproj/project.pbxproj" version_lines REGEX "MARKETING_VERSION = ")
list(GET version_lines 0 version_line)
string(REGEX MATCH "[0-9]+\\.[0-9]+\\.[0-9]+" VOK_VERSION "${version_line}")
project(vopenkey VERSION ${VOK_VERSION} LANGUAGES C CXX)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
include(GNUInstallDirs)

find_package(PkgConfig REQUIRED)
find_package(Threads REQUIRED)
pkg_check_modules(DEPS REQUIRED IMPORTED_TARGET gtk+-3.0 ibus-1.0 x11 atspi-2 ayatana-appindicator3-0.1 libcurl libsecret-1)

# the data inside the program
find_program(GLIB_COMPILE_RESOURCES glib-compile-resources REQUIRED)
set(engine "${CMAKE_CURRENT_SOURCE_DIR}/../engine")
set(resources "${CMAKE_CURRENT_SOURCE_DIR}/data/vopenkey.gresource.xml")
file(GLOB resource_files "${CMAKE_CURRENT_SOURCE_DIR}/data/icons/*.png" "${engine}/dictionaries/*" "${engine}/ai/*.json" "${engine}/snippets/*.json" "${engine}/donation/*.bmp")
add_custom_command(OUTPUT resources.c
    COMMAND ${GLIB_COMPILE_RESOURCES} --generate-source --target=resources.c --sourcedir=${CMAKE_CURRENT_SOURCE_DIR}/data --sourcedir=${engine} ${resources}
    DEPENDS ${resources} ${resource_files} "${CMAKE_CURRENT_SOURCE_DIR}/data/dictionaries-readme.txt")

file(GLOB sources CONFIGURE_DEPENDS src/*.cpp ${engine}/*.cpp)
add_executable(vopenkey ${sources} resources.c)
target_compile_definitions(vopenkey PRIVATE LINUX VOK_VERSION="${VOK_VERSION}")
target_compile_options(vopenkey PRIVATE $<$<COMPILE_LANGUAGE:CXX>:-Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers>)
target_link_libraries(vopenkey PRIVATE PkgConfig::DEPS Threads::Threads)

configure_file(data/vopenkey.xml.in vopenkey.xml @ONLY)
install(TARGETS vopenkey RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/vopenkey.xml DESTINATION ${CMAKE_INSTALL_DATADIR}/ibus/component)
install(FILES data/vn.io.lssoft.vopenkey.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES data/icons/vopenkey.png DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/256x256/apps)
install(FILES data/mcp.json DESTINATION ${CMAKE_INSTALL_DATADIR}/vopenkey)

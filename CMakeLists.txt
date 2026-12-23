cmake_minimum_required(VERSION 3.16)
project(vuz-unikey VERSION 1.0.5 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_compile_options(-Wall -Wextra -Wpedantic)

find_package(PkgConfig REQUIRED)
pkg_check_modules(IBUS REQUIRED ibus-1.0)
pkg_check_modules(GTK3 REQUIRED gtk+-3.0)
pkg_check_modules(X11 REQUIRED x11)
pkg_check_modules(XTST REQUIRED xtst)

# Core library (pure C++20)
add_library(unikey_core STATIC
    src/core/vietnamese_engine.cpp
    src/core/charset_converter.cpp
    src/core/config_manager.cpp
)
target_include_directories(unikey_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

# IBus engine binary
add_executable(ibus-engine-unikey-ubuntu
    src/ibus/main.cpp
    src/ibus/unikey_ibus_engine.cpp
    src/platform/key_sender.cpp
)
target_include_directories(ibus-engine-unikey-ubuntu PRIVATE
    ${IBUS_INCLUDE_DIRS}
    ${X11_INCLUDE_DIRS}
    ${XTST_INCLUDE_DIRS}
)
target_link_libraries(ibus-engine-unikey-ubuntu PRIVATE
    unikey_core
    ${IBUS_LIBRARIES}
    ${X11_LIBRARIES}
    ${XTST_LIBRARIES}
)
target_compile_definitions(ibus-engine-unikey-ubuntu PRIVATE
    UNIKEY_VERSION="${PROJECT_VERSION}"
    UNIKEY_DATA_DIR="${CMAKE_INSTALL_PREFIX}/share/unikey-ubuntu"
    UNIKEY_BIN_DIR="${CMAKE_INSTALL_PREFIX}/bin"
)

# GTK3 Settings GUI
add_executable(unikey-ubuntu-gui
    src/gui/gui_main.cpp
    src/gui/settings_window.cpp
)
target_include_directories(unikey-ubuntu-gui PRIVATE
    ${GTK3_INCLUDE_DIRS}
)
target_link_libraries(unikey-ubuntu-gui PRIVATE
    unikey_core
    ${GTK3_LIBRARIES}
)

# Unit tests
enable_testing()
add_executable(unikey_tests
    tests/test_main.cpp
)
target_link_libraries(unikey_tests PRIVATE unikey_core)
add_test(NAME unikey_core_tests COMMAND unikey_tests)

add_executable(key_sender_tests tests/test_key_sender.cpp src/platform/key_sender.cpp)
target_include_directories(key_sender_tests PRIVATE ${IBUS_INCLUDE_DIRS} ${X11_INCLUDE_DIRS} ${XTST_INCLUDE_DIRS})
target_link_libraries(key_sender_tests PRIVATE unikey_core ${IBUS_LIBRARIES} ${X11_LIBRARIES} ${XTST_LIBRARIES})
add_test(NAME key_sender_tests COMMAND key_sender_tests)

# Install rules
install(TARGETS ibus-engine-unikey-ubuntu
    RUNTIME DESTINATION libexec
)
install(TARGETS unikey-ubuntu-gui
    RUNTIME DESTINATION bin
)
configure_file(data/unikey-ubuntu.xml.in unikey-ubuntu.xml @ONLY)
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/unikey-ubuntu.xml"
    DESTINATION /usr/share/ibus/component
)
install(FILES data/unikey-ubuntu.desktop
    DESTINATION /usr/share/applications
)

option(VUZ_BUILD_DEB "Enable Debian package generation" OFF)
if(VUZ_BUILD_DEB)
    if(NOT CMAKE_INSTALL_PREFIX STREQUAL "/usr")
        message(FATAL_ERROR "Build the .deb with -DCMAKE_INSTALL_PREFIX=/usr")
    endif()

    install(FILES data/99-unikey-ubuntu-uinput.rules
        DESTINATION lib/udev/rules.d
    )

    set(CPACK_GENERATOR DEB)
    set(CPACK_PACKAGING_INSTALL_PREFIX "/usr")
    set(CPACK_PACKAGE_CONTACT "VuzLe")
    set(CPACK_PACKAGE_HOMEPAGE_URL "https://github.com/VuLeCoder/Vuz-Unikey")
    set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Vietnamese input method for IBus")
    set(CPACK_DEBIAN_PACKAGE_SECTION "utils")
    set(CPACK_DEBIAN_PACKAGE_DEPENDS "ibus")
    set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
    set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)
    include(CPack)
endif()

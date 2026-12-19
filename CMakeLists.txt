cmake_minimum_required(VERSION 3.16)
project(vuz-unikey VERSION 1.0.3 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_compile_options(-Wall -Wextra -Wpedantic)

option(VUZ_BUILD_IBUS "Build the IBus backend" ON)
option(VUZ_BUILD_GUI "Build the GTK3 settings GUI" ON)
option(VUZ_BUILD_FCITX5 "Build the native Fcitx5 addon" OFF)

if(VUZ_BUILD_IBUS OR VUZ_BUILD_GUI)
    find_package(PkgConfig REQUIRED)
endif()
if(VUZ_BUILD_IBUS)
    pkg_check_modules(IBUS REQUIRED ibus-1.0)
    pkg_check_modules(X11 REQUIRED x11)
    pkg_check_modules(XTST REQUIRED xtst)
endif()
if(VUZ_BUILD_GUI)
    pkg_check_modules(GTK3 REQUIRED gtk+-3.0)
endif()

# Core library (pure C++20)
add_library(unikey_core STATIC
    src/core/vietnamese_engine.cpp
    src/core/charset_converter.cpp
    src/core/config_manager.cpp
)
set_target_properties(unikey_core PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_include_directories(unikey_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

# IBus engine binary
if(VUZ_BUILD_IBUS)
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

endif()

# GTK3 Settings GUI
if(VUZ_BUILD_GUI)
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

endif()

# Native Fcitx5 addon (no IBus, X11 or uinput dependency)
if(VUZ_BUILD_FCITX5)
    add_subdirectory(src/fcitx5)
endif()

# Unit tests
enable_testing()
add_executable(unikey_tests
    tests/test_main.cpp
)
target_link_libraries(unikey_tests PRIVATE unikey_core)
add_test(NAME unikey_core_tests COMMAND unikey_tests)

if(VUZ_BUILD_IBUS)
add_executable(key_sender_tests tests/test_key_sender.cpp src/platform/key_sender.cpp)
target_include_directories(key_sender_tests PRIVATE ${IBUS_INCLUDE_DIRS} ${X11_INCLUDE_DIRS} ${XTST_INCLUDE_DIRS})
target_link_libraries(key_sender_tests PRIVATE unikey_core ${IBUS_LIBRARIES} ${X11_LIBRARIES} ${XTST_LIBRARIES})
add_test(NAME key_sender_tests COMMAND key_sender_tests)

endif()

add_executable(fcitx5_guard_tests tests/test_fcitx5_guard.cpp)
target_link_libraries(fcitx5_guard_tests PRIVATE unikey_core)
add_test(NAME fcitx5_guard_tests COMMAND fcitx5_guard_tests)

# Install rules
if(VUZ_BUILD_IBUS)
install(TARGETS ibus-engine-unikey-ubuntu
    RUNTIME DESTINATION libexec
)
configure_file(data/unikey-ubuntu.xml.in unikey-ubuntu.xml @ONLY)
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/unikey-ubuntu.xml"
    DESTINATION /usr/share/ibus/component
)
endif()
if(VUZ_BUILD_GUI)
install(TARGETS unikey-ubuntu-gui RUNTIME DESTINATION bin)
install(FILES data/unikey-ubuntu.desktop
    DESTINATION /usr/share/applications
)

endif()

option(VUZ_BUILD_DEB "Enable Debian package generation" OFF)
if(VUZ_BUILD_DEB)
    if(NOT CMAKE_INSTALL_PREFIX STREQUAL "/usr")
        message(FATAL_ERROR "Build the .deb with -DCMAKE_INSTALL_PREFIX=/usr")
    endif()

    if(VUZ_BUILD_IBUS)
        install(FILES data/99-unikey-ubuntu-uinput.rules DESTINATION lib/udev/rules.d)
    endif()

    set(CPACK_GENERATOR DEB)
    set(CPACK_PACKAGING_INSTALL_PREFIX "/usr")
    set(CPACK_PACKAGE_CONTACT "VuzLe")
    set(CPACK_PACKAGE_HOMEPAGE_URL "https://github.com/VuLeCoder/Vuz-Unikey")
    set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Vietnamese input method for Linux")
    set(CPACK_DEBIAN_PACKAGE_SECTION "utils")
    set(VUZ_RUNTIME_DEPS "")
    if(VUZ_BUILD_IBUS)
        list(APPEND VUZ_RUNTIME_DEPS ibus)
    endif()
    if(VUZ_BUILD_FCITX5)
        list(APPEND VUZ_RUNTIME_DEPS fcitx5)
    endif()
    string(JOIN ", " CPACK_DEBIAN_PACKAGE_DEPENDS ${VUZ_RUNTIME_DEPS})
    set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
    set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)
    include(CPack)
endif()

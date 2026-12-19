find_package(Fcitx5Core 5.1 REQUIRED)

add_library(vuz-unikey-fcitx5 MODULE engine.cpp)
target_link_libraries(vuz-unikey-fcitx5 PRIVATE unikey_core Fcitx5::Core)
set_target_properties(vuz-unikey-fcitx5 PROPERTIES PREFIX "")
install(TARGETS vuz-unikey-fcitx5 DESTINATION "${FCITX_INSTALL_LIBDIR}/fcitx5")
configure_file("${PROJECT_SOURCE_DIR}/data/fcitx5/addon/vuz-unikey.conf.in"
               vuz-unikey-addon.conf @ONLY)
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/vuz-unikey-addon.conf"
        DESTINATION "${FCITX_INSTALL_PKGDATADIR}/addon" RENAME vuz-unikey.conf)
install(FILES "${PROJECT_SOURCE_DIR}/data/fcitx5/inputmethod/vuz-unikey.conf"
        DESTINATION "${FCITX_INSTALL_PKGDATADIR}/inputmethod")

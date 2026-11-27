# LICENSE

install (FILES "${CMAKE_SOURCE_DIR}/LICENSE" DESTINATION "${CMAKE_INSTALL_FULL_DATADIR}/licenses/ayatana-appindicator-keyboard")

# ayatana-appindicator-keyboard.desktop

find_package (Intltool REQUIRED)
configure_file ("${CMAKE_CURRENT_SOURCE_DIR}/ayatana-appindicator-keyboard.desktop.in" "${CMAKE_CURRENT_BINARY_DIR}/ayatana-appindicator-keyboard.desktop.intl" @ONLY)
intltool_merge_translations ("ayatana-appindicator-keyboard.desktop.intl" "ayatana-appindicator-keyboard.desktop" ALL UTF8)
install (FILES "${CMAKE_CURRENT_BINARY_DIR}/ayatana-appindicator-keyboard.desktop" DESTINATION "${CMAKE_INSTALL_FULL_SYSCONFDIR}/xdg/autostart")

# Icons

install (DIRECTORY "icons/" DESTINATION "${CMAKE_INSTALL_FULL_DATADIR}/icons")

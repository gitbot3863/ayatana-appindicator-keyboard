# ayatana-appindicator-keyboard

add_executable ("ayatana-appindicator-keyboard" main.c indicator.c keyboard.c)
target_compile_definitions ("ayatana-appindicator-keyboard" PRIVATE G_LOG_DOMAIN="ayatana-appindicator-keyboard" LOCALEDIR="${CMAKE_INSTALL_FULL_LOCALEDIR}" GETTEXT_PACKAGE="ayatana-appindicator-keyboard")
target_link_libraries ("ayatana-appindicator-keyboard" PRIVATE PkgConfig::PROJECT)
install (TARGETS "ayatana-appindicator-keyboard" RUNTIME DESTINATION ${CMAKE_INSTALL_FULL_BINDIR})

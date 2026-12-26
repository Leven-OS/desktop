# SPDX-FileCopyrightText: 2026 Leven OS contributors
# SPDX-License-Identifier: GPL-3.0-or-later
# Lock screen: kscreenlocker look package (it verifies the password) and our QML plugin
add_library(lockscreen MODULE src/lockscreen.cpp src/computer.cpp src/computer.h src/alarm.h ${CMAKE_CURRENT_SOURCE_DIR}/../shell/src/property-value.cpp ${CMAKE_CURRENT_SOURCE_DIR}/../shell/src/property-value.h)
target_include_directories(lockscreen PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../shell/src)
target_link_libraries(lockscreen PRIVATE design designplugin Qt6::Quick Qt6::DBus)
set_target_properties(lockscreen PROPERTIES PREFIX "lib" LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/qml/Environment/HeldLock)
qt_add_resources(lockscreen lockscreen_qml PREFIX /HeldLock FILES qml/HeldLock.qml qml/Music.qml qml/Media.qml qml/People.qml qml/Pill.qml)
# Design is in qrc:/Design, not on the default qrc:/qt/qml path; link it with a prefer qmldir
get_target_property(qmldir design QT_QML_MODULE_OUTPUT_DIRECTORY)
set(qmldir ${qmldir}/qmldir)
set_source_files_properties(${qmldir} PROPERTIES GENERATED TRUE QT_RESOURCE_ALIAS qmldir)
qt_add_resources(lockscreen design_link PREFIX /qt/qml/Design FILES ${qmldir})
translate(lockscreen lockscreen)
file(WRITE ${CMAKE_BINARY_DIR}/qml/Environment/HeldLock/qmldir "module Environment.HeldLock\nplugin lockscreen\n")
set(bundle ${CMAKE_BINARY_DIR}/share/plasma/shells/${PROJECT_ID})
configure_file(package/metadata.json.in ${bundle}/metadata.json @ONLY)
configure_file(package/LockScreen.qml ${bundle}/contents/lockscreen/LockScreen.qml COPYONLY)
install(TARGETS lockscreen DESTINATION ${KDE_INSTALL_QMLDIR}/Environment/HeldLock)
install(FILES ${CMAKE_BINARY_DIR}/qml/Environment/HeldLock/qmldir DESTINATION ${KDE_INSTALL_QMLDIR}/Environment/HeldLock)
install(DIRECTORY ${bundle} DESTINATION ${KDE_INSTALL_DATADIR}/plasma/shells)

# SPDX-FileCopyrightText: 2026 Leven OS contributors
# SPDX-License-Identifier: GPL-3.0-or-later
# Login screen for greetd; greetd verifies the password via PAM
qt_add_executable(leven-greeter src/main.cpp src/greetd.cpp src/greetd.h src/people.cpp src/people.h src/desktop.cpp src/desktop.h src/looks.cpp src/looks.h
    ${CMAKE_CURRENT_SOURCE_DIR}/../lockscreen/src/computer.cpp ${CMAKE_CURRENT_SOURCE_DIR}/../lockscreen/src/computer.h ${CMAKE_CURRENT_SOURCE_DIR}/../shell/src/property-value.cpp ${CMAKE_CURRENT_SOURCE_DIR}/../shell/src/property-value.h)
target_include_directories(leven-greeter PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../lockscreen/src ${CMAKE_CURRENT_SOURCE_DIR}/../shell/src)
qt_add_qml_module(leven-greeter URI Greeter VERSION 1.0 RESOURCE_PREFIX /
    QML_FILES qml/ScreenView.qml qml/Centered.qml qml/Household.qml qml/Clock.qml qml/Person.qml qml/Secret.qml qml/SheetColor.qml qml/Corners.qml)
target_link_libraries(leven-greeter PRIVATE design designplugin Qt6::Quick Qt6::DBus KF6::ConfigCore)
translate(leven-greeter greeter)
install(TARGETS leven-greeter DESTINATION ${KDE_INSTALL_BINDIR})

# Saves the look set in Settings, admin approves via pkexec
add_executable(leven-greeter-apply helper/main.cpp src/looks.cpp src/looks.h)
target_include_directories(leven-greeter-apply PRIVATE src)
target_compile_definitions(leven-greeter-apply PRIVATE GREETER_SESSION="${GREETER_SESSION}")
target_link_libraries(leven-greeter-apply PRIVATE Qt6::Core)
install(TARGETS leven-greeter-apply DESTINATION ${KDE_INSTALL_LIBEXECDIR})
configure_file(helper/greeter.policy.in ${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_ID}.greeter.policy @ONLY)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_ID}.greeter.policy DESTINATION ${KDE_INSTALL_DATADIR}/polkit-1/actions)

# What greetd runs, and folders for saved looks
set(BIN ${KDE_INSTALL_FULL_BINDIR})
set(LIBEXEC ${KDE_INSTALL_FULL_LIBEXECDIR})
configure_file(session/leven-greeter-session.in ${CMAKE_CURRENT_BINARY_DIR}/leven-greeter-session @ONLY)
configure_file(session/leven-greeter.conf.in ${CMAKE_CURRENT_BINARY_DIR}/leven-greeter.conf @ONLY)
install(PROGRAMS ${CMAKE_CURRENT_BINARY_DIR}/leven-greeter-session DESTINATION ${KDE_INSTALL_LIBEXECDIR})
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/leven-greeter.conf DESTINATION lib/tmpfiles.d)

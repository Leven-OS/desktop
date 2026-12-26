# SPDX-FileCopyrightText: 2026 Leven OS contributors
# SPDX-License-Identifier: GPL-3.0-or-later
find_package(LayerShellQt REQUIRED)
# Admin password prompt: agent (agent.cpp) starts the window, the polkit helper verifies
find_package(PolkitQt6-1 REQUIRED)
qt_add_library(authprompt STATIC)
qt_add_qml_module(authprompt URI Verification VERSION 1.0 RESOURCE_PREFIX / SOURCES src/request.cpp src/request.h src/window.cpp src/window.h QML_FILES qml/Secret.qml)
target_link_libraries(authprompt PUBLIC design designplugin Qt6::Quick PRIVATE LayerShellQt::Interface)
add_executable(authprompt-trial tests/replacement.cpp)
target_link_libraries(authprompt-trial PRIVATE authprompt authpromptplugin)
translate(authprompt-trial authprompt)
add_executable(leven-authprompt src/main.cpp)
target_link_libraries(leven-authprompt PRIVATE authprompt authpromptplugin KF6::Service KF6::CoreAddons)
translate(leven-authprompt authprompt)
add_executable(leven-authprompt-watcher src/agent.cpp)
target_compile_definitions(leven-authprompt-watcher PRIVATE WINDOW="${KDE_INSTALL_FULL_LIBEXECDIR}/leven-authprompt")
target_link_libraries(leven-authprompt-watcher PRIVATE Qt6::Core PolkitQt6-1::Agent)
install(TARGETS leven-authprompt leven-authprompt-watcher DESTINATION ${KDE_INSTALL_LIBEXECDIR})

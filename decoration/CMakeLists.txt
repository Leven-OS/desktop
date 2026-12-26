# SPDX-FileCopyrightText: 2026 Leven OS contributors
# SPDX-License-Identifier: GPL-3.0-or-later
find_package(KDecoration3 REQUIRED)
# Decoration for all windows; runs inside KWin, so only painting and one shell call
add_library(decoration MODULE decoration.cpp decoration.h shadow.cpp shadow.h color-switcher.h)
target_link_libraries(decoration PRIVATE savedData KDecoration3::KDecoration KF6::CoreAddons Qt6::DBus Qt6::Qml)
set_target_properties(decoration PROPERTIES PREFIX "" OUTPUT_NAME ${PROJECT_ID}.decoration LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/plugins/org.kde.kdecoration3)
translate(decoration decoration)
install(TARGETS decoration DESTINATION ${KDE_INSTALL_PLUGINDIR}/org.kde.kdecoration3)

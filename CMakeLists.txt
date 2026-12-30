# SPDX-FileCopyrightText: 2026 Project authors
# SPDX-License-Identifier: GPL-3.0-or-later
cmake_minimum_required(VERSION 3.24)
project(desktop VERSION 26.12.8 LANGUAGES C CXX)
if(PROJECT_IS_TOP_LEVEL)
    set(PLATFORM_CASTI "services;services/devices;services/accounts;backup;calendar;language;programs;math")
    include(cmake/parts.cmake)
    parts(platform design)
    enable_testing()
endif()

# Known to both Settings and the admin rule
set(GREETER_HELPER ${KDE_INSTALL_FULL_LIBEXECDIR}/leven-greeter-apply)
set(GREETER_SESSION ${KDE_INSTALL_FULL_LIBEXECDIR}/leven-greeter-session)
add_subdirectory(decoration)
add_subdirectory(shell)
add_subdirectory(lockscreen)
add_subdirectory(greeter)
add_subdirectory(authprompt)
add_subdirectory(session)
add_subdirectory(settings)

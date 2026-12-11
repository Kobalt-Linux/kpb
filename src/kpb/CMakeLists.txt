# SPDX-License-Identifier: GPL-3.0-or-later
include(GNUInstallDirs)

# The command line, as a library so that tests can reach it (D61: only the CLI
# talks to the terminal).
add_library(kpb_cli STATIC
    application.cpp
    command_line.cpp
    command_text.cpp
    display_text.cpp
    escaped_output.cpp
    commands/build_command.cpp
    commands/clean_command.cpp
    commands/files_command.cpp
    commands/history_command.cpp
    commands/info_command.cpp
    commands/install_command.cpp
    commands/mark_command.cpp
    commands/owns_command.cpp
    commands/query_command.cpp
    commands/remove_command.cpp
    commands/verify_command.cpp
    exit_status.cpp
    help_text.cpp
    installed_database.cpp
    package_display.cpp
    settings_loader.cpp
    terminal.cpp
    transaction_flow.cpp
    transaction_summary.cpp)
target_include_directories(kpb_cli PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(kpb_cli PUBLIC libkpb PRIVATE kpb_warnings)
target_compile_definitions(kpb_cli PRIVATE
    KPB_VERSION="${PROJECT_VERSION}"
    KPB_LIBEXEC_DIR="${CMAKE_INSTALL_FULL_LIBEXECDIR}/kpb"
    KPB_LOCALE_DIR="${CMAKE_INSTALL_FULL_LOCALEDIR}"
    KPB_CONFIG_DIR="${CMAKE_INSTALL_FULL_SYSCONFDIR}/kpb")

add_executable(kpb main.cpp)
target_link_libraries(kpb PRIVATE kpb_cli kpb_warnings)

install(TARGETS kpb RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(PROGRAMS
    ${PROJECT_SOURCE_DIR}/libexec/kpbuild-dump
    ${PROJECT_SOURCE_DIR}/libexec/kpbuild-run
    DESTINATION ${CMAKE_INSTALL_LIBEXECDIR}/kpb)

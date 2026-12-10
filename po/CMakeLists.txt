# SPDX-License-Identifier: GPL-3.0-or-later
# Translations (D59, D155): po/<language>.po compiled to kpb.mo and installed
# under <prefix>/share/locale. `cmake --build <dir> --target kpb-pot` refreshes
# po/kpb.pot from the sources.
include(GNUInstallDirs)

find_program(MSGFMT_PROGRAM msgfmt REQUIRED)
find_program(XGETTEXT_PROGRAM xgettext)

file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/LINGUAS" kpb_languages REGEX "^[^#]")

set(kpb_catalogs)
foreach(language IN LISTS kpb_languages)
    set(catalog "${CMAKE_CURRENT_BINARY_DIR}/${language}/LC_MESSAGES/kpb.mo")
    add_custom_command(
        OUTPUT "${catalog}"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/${language}/LC_MESSAGES"
        COMMAND "${MSGFMT_PROGRAM}" --check --output-file "${catalog}"
                "${CMAKE_CURRENT_SOURCE_DIR}/${language}.po"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/${language}.po"
        VERBATIM)
    list(APPEND kpb_catalogs "${catalog}")
    install(FILES "${catalog}" DESTINATION "${CMAKE_INSTALL_LOCALEDIR}/${language}/LC_MESSAGES")
endforeach()
add_custom_target(kpb-translations ALL DEPENDS ${kpb_catalogs})

if(XGETTEXT_PROGRAM)
    add_custom_target(kpb-pot
        COMMAND "${CMAKE_SOURCE_DIR}/po/update-pot.sh" "${XGETTEXT_PROGRAM}"
        WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
        VERBATIM)
endif()

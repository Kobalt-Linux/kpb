# SPDX-License-Identifier: GPL-3.0-or-later

add_library(libkpb STATIC
    core/error.cpp
    core/number_parsing.cpp
    version/constraint.cpp
    version/constraint_operator.cpp
    version/name_rules.cpp
    version/pkgver_comparison.cpp
    version/pkgver_rules.cpp
    version/version.cpp
    version/version_comparison.cpp
)

set_target_properties(libkpb PROPERTIES OUTPUT_NAME kpb)

# Headers live next to their sources; includes are written as "module/file.hpp".
target_include_directories(libkpb PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")

target_link_libraries(libkpb PRIVATE kpb_warnings)

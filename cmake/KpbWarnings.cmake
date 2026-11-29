# SPDX-License-Identifier: GPL-3.0-or-later

# Interface target carrying the project's warning flags (docs/convencoes.md, section 5).
add_library(kpb_warnings INTERFACE)

target_compile_options(kpb_warnings INTERFACE -Wall -Wextra -Wpedantic)

if(KPB_WERROR)
    target_compile_options(kpb_warnings INTERFACE -Werror)
endif()

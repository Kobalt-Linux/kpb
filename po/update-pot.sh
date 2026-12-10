#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Extracts the source messages into po/kpb.pot (D59). Keywords: i18n::tr()
# translates at once, i18n::marked() marks a message translated later.
set -euo pipefail

xgettext=${1:-xgettext}
mapfile -t sources < <(git ls-files --cached --others --exclude-standard 'src/*.cpp' 'src/*.hpp' | sort)
"$xgettext" --language=C++ --from-code=UTF-8 --keyword=tr --keyword=marked \
    --add-comments=TRANSLATORS: --package-name=kpb --msgid-bugs-address='' \
    --no-location --sort-output --output=po/kpb.pot "${sources[@]}"

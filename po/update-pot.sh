#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Extracts the source messages into po/kpb.pot (D59). Keywords: i18n::tr()
# translates at once, i18n::tr_plural() picks the plural form (D198), and
# i18n::marked() marks a message translated later.
set -euo pipefail

xgettext=${1:-xgettext}
# Tracked and untracked files that still exist.
sources=()
while read -r file; do
    if [[ -e $file ]]; then
        sources+=("$file")
    fi
done < <(git ls-files --cached --others --exclude-standard 'src/*.cpp' 'src/*.hpp' | sort)
"$xgettext" --language=C++ --from-code=UTF-8 --keyword=tr --keyword=tr_plural:1,2 --keyword=marked \
    --add-comments=TRANSLATORS: --package-name=kpb --msgid-bugs-address='' \
    --no-location --sort-output --output=po/kpb.pot "${sources[@]}"

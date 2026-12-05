#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Runs a test program as root. Already root (the development container), it
# just runs it. Otherwise it enters new user and mount namespaces; when the
# user has subordinate IDs (/etc/subuid, /etc/subgid) and newuidmap is
# available, those are mapped from ID 1 on, so files can belong to system
# accounts too.
set -euo pipefail

# Already root, as in the development container: nothing to map.
if [[ $(id -u) -eq 0 ]]; then
    exec "$@"
fi

user=$(id -un)
arguments=(--user --map-root-user --mount)

subordinate_range() {
    local line
    line=$(grep -m1 "^${user}:" "$1" 2>/dev/null) || return 1
    local start count
    start=$(cut -d: -f2 <<<"$line")
    count=$(cut -d: -f3 <<<"$line")
    echo "1:${start}:$((count - 1))"
}

if command -v newuidmap >/dev/null && command -v newgidmap >/dev/null &&
    uids=$(subordinate_range /etc/subuid) && gids=$(subordinate_range /etc/subgid); then
    arguments+=(--map-users="$uids" --map-groups="$gids")
fi

exec unshare "${arguments[@]}" "$@"

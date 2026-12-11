#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Runs a command in the KPB development container, with the repository mounted
# at /src. The image is built on first use.
#
#   container/dev.sh check            build, all tests, format and shellcheck
#   container/dev.sh build            build only
#   container/dev.sh test             build and run the tests
#   container/dev.sh format           reformat the sources
#   container/dev.sh tidy [file...]   clang-tidy; by default the changed .cpp files
#   container/dev.sh shell            a shell inside the container
#   container/dev.sh rebuild          build the image again
#
# Podman is the expected engine: rootless, the container's root is the user
# running it, so files written to the repository keep that owner. Another
# engine can be named in KPB_CONTAINER_ENGINE.
set -euo pipefail

repository=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
engine=${KPB_CONTAINER_ENGINE:-podman}
image=localhost/kpb-dev

build_image() {
    "$engine" build --tag "$image" --file "$repository/container/Containerfile" \
        "$repository/container"
}

if [[ ${1:-} == rebuild ]]; then
    build_image
    exit
fi
if ! "$engine" image inspect "$image" >/dev/null 2>&1; then
    build_image
fi

terminal=()
if [[ -t 0 && -t 1 ]]; then
    terminal=(--interactive --tty)
fi

# CAP_SYS_ADMIN lets builds as root create their PID namespace, as on a real
# system (D184). It stays inside the container's user namespace.
exec "$engine" run --rm "${terminal[@]}" --cap-add=SYS_ADMIN \
    --volume "$repository:/src:Z" --workdir /src \
    "$image" container/inside.sh "$@"

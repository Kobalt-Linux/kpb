#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
#
# The commands of container/dev.sh, run inside the development container.
set -euo pipefail

build_directory=build/container

configure() {
    cmake -S . -B "$build_directory" -G Ninja -DKPB_WERROR=ON \
        -DCMAKE_EXPORT_COMPILE_COMMANDS=ON >/dev/null
}

build() {
    configure
    cmake --build "$build_directory"
}

run_tests() {
    # Unit tests as an ordinary user (some need not to be root, D76);
    # integration tests as root (they chown and chroot).
    setpriv --reuid=kpb --regid=kpb --init-groups "$build_directory/tests/kpb_unit_tests"
    # The container has CAP_SYS_ADMIN (container/dev.sh), so builds as root get
    # their PID namespace, as on a real system. The leftover test runs once
    # more without it, for the fallback of D184.
    KPB_TEST_EXPECT_PID_NAMESPACE=1 tests/integration/run-in-namespace.sh \
        "$build_directory/tests/kpb_integration_tests"
    KPB_TEST_EXPECT_PID_NAMESPACE=0 capsh --drop=cap_sys_admin \
        --shell="$build_directory/tests/kpb_integration_tests" -- "[leftovers]"
}

# Tracked and untracked files that exist: new files are checked before their
# first commit, and deleted ones are not.
existing_files() {
    local file
    git ls-files --cached --others --exclude-standard "$@" | while read -r file; do
        if [[ -e $file ]]; then
            echo "$file"
        fi
    done
}

sources() {
    existing_files '*.cpp' '*.hpp'
}

check_format() {
    local files
    mapfile -t files < <(sources)
    clang-format --dry-run --Werror "${files[@]}"
}

reformat() {
    local files
    mapfile -t files < <(sources)
    clang-format -i "${files[@]}"
}

check_scripts() {
    local scripts
    mapfile -t scripts < <(existing_files '*.sh')
    shellcheck "${scripts[@]}"
}

# The .cpp files changed against HEAD, including new ones: a whole run is slow.
changed_sources() {
    local file
    { git diff --name-only HEAD; git ls-files --others --exclude-standard; } |
        grep '\.cpp$' | sort -u | while read -r file; do
        if [[ -e $file ]]; then
            echo "$file"
        fi
    done
}

tidy() {
    local files=("$@")
    if [[ ${#files[@]} -eq 0 ]]; then
        mapfile -t files < <(changed_sources)
    fi
    if [[ ${#files[@]} -eq 0 ]]; then
        echo "nothing changed"
        return
    fi
    configure
    clang-tidy --quiet -p "$build_directory" "${files[@]}"
}

command=${1:-check}
shift || true
case $command in
check)
    build
    run_tests
    check_format
    check_scripts
    ;;
build) build ;;
test)
    build
    run_tests
    ;;
format) reformat ;;
tidy) tidy "$@" ;;
shell) exec bash ;;
*)
    echo "unknown command: $command (see container/dev.sh)" >&2
    exit 2
    ;;
esac

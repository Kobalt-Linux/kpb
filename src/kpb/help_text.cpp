// SPDX-License-Identifier: GPL-3.0-or-later
#include "help_text.hpp"

#include "i18n/translation.hpp"

namespace kpb::cli {

std::string help_text() {
    return i18n::tr(R"(Usage: kpb [options] <command> [command options] [arguments]

Commands:
  build [dir]          build the KPBUILD in dir (default: the current directory)
      --install        install the package afterwards (root only)
      --nocheck        skip check()
      --keep           keep the build directory after success
      --clean          remove the build directory even after a failure
  install <file...>    install or upgrade package files
      --reinstall      allow installing the same version again
      --downgrade      allow installing an older version
      --asdeps         mark the packages as installed as dependencies
      --asexplicit     mark the packages as explicitly installed
  remove <name...>     remove installed packages
  query [name]         list installed packages, or show one
      --explicit       only explicitly installed packages
      --deps           only packages installed as dependencies
      --orphans        only dependencies that nothing needs
  info <file>          show the metadata of a package file
  files <name>         list the files of an installed package
  owns <path>          show which package owns a path
  history              list the transactions
  mark <name...>       change why packages are installed (--explicit or --deps)
  verify [name...]     compare installed packages with the disk
  clean                remove cached packages that are not installed, and sources
      --all            also remove the installed versions

Options:
  --root <dir>         operate on another root
  --config <file>      use another kpb.conf
  --yes                do not ask for confirmation (except with --break-deps)
  --break-deps         turn dependency checks off (install, remove, build --install);
                       always confirmed on a terminal
  -h, --help           show this help
  --version            show the version

Exit status:
  0  success
  1  error
  2  incorrect usage
  3  another transaction holds the lock
  4  refused by a check (dependency, breakage, conflict, owner))");
}

} // namespace kpb::cli

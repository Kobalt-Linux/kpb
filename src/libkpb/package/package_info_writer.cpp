// SPDX-License-Identifier: GPL-3.0-or-later
#include "package/package_info_writer.hpp"

#include <string_view>
#include <vector>

namespace kpb::package {

namespace {

void write(std::string& text, std::string_view key, std::string_view value) {
    text += key;
    text += " = ";
    text += value;
    text += '\n';
}

void write_constraints(std::string& text, std::string_view key,
                       const std::vector<version::Constraint>& constraints) {
    for (const version::Constraint& constraint : constraints) {
        write(text, key, constraint.to_string());
    }
}

} // namespace

std::string to_package_info_text(const PackageInfo& info) {
    std::string text;
    write(text, "format", std::to_string(package_info_format));
    write(text, "pkgname", info.pkgname);
    write(text, "pkgver", info.version.to_string());
    write(text, "pkgdesc", info.pkgdesc);
    if (info.url) {
        write(text, "url", *info.url);
    }
    write(text, "arch", info.arch);
    for (const std::string& license : info.licenses) {
        write(text, "license", license);
    }
    write(text, "builddate", std::to_string(info.builddate));
    if (info.packager) {
        write(text, "packager", *info.packager);
    }
    write(text, "size", std::to_string(info.size));
    write_constraints(text, "depend", info.depends);
    for (const OptionalDependency& optional : info.optdepends) {
        write(text, "optdepend", optional.name + ": " + optional.reason);
    }
    write_constraints(text, "provide", info.provides);
    write_constraints(text, "conflict", info.conflicts);
    write_constraints(text, "replace", info.replaces);
    for (const std::string& backup : info.backups) {
        write(text, "backup", backup);
    }
    return text;
}

} // namespace kpb::package

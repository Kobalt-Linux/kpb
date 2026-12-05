// SPDX-License-Identifier: GPL-3.0-or-later
#include "package/package_file_name.hpp"

namespace kpb::package {

std::string package_file_name(const PackageInfo& info) {
    std::string version = info.version.to_string();
    if (const auto colon = version.find(':'); colon != std::string::npos) {
        version.erase(0, colon + 1);
    }
    return info.pkgname + "-" + version + "-" + info.arch + std::string(package_extension);
}

} // namespace kpb::package

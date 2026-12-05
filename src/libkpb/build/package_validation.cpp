// SPDX-License-Identifier: GPL-3.0-or-later
#include "build/package_validation.hpp"

#include "package/package_file.hpp"
#include "package/payload_sink.hpp"

namespace kpb::build {

namespace {

/// Accepts the payload without keeping it: the checks happen while reading.
class DiscardingSink final : public package::PayloadSink {
public:
    core::Expected<void> add_directory(const package::ManifestEntry& /*entry*/) override {
        return {};
    }
    core::Expected<void> add_symlink(const package::ManifestEntry& /*entry*/) override {
        return {};
    }
    core::Expected<void> begin_file(const package::ManifestEntry& /*entry*/) override {
        return {};
    }
    core::Expected<void> write_file_data(std::span<const std::uint8_t> /*data*/) override {
        return {};
    }
    core::Expected<void> end_file(const package::ManifestEntry& /*entry*/) override { return {}; }
};

} // namespace

core::Expected<package::PackageInfo> validate_built_package(const std::filesystem::path& file) {
    auto package = package::PackageFile::open(file);
    if (!package) {
        return std::unexpected(package.error());
    }
    DiscardingSink sink;
    if (auto read = package->read_payload(sink); !read) {
        return std::unexpected(read.error());
    }
    return package->info();
}

} // namespace kpb::build

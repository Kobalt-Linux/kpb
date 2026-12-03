// SPDX-License-Identifier: GPL-3.0-or-later
#include "transaction/package_inspection.hpp"

#include <utility>

#include "package/manifest_writer.hpp"
#include "package/package_info_writer.hpp"
#include "package/payload_sink.hpp"
#include "transaction/host_architecture.hpp"

namespace kpb::transaction {

namespace {

constexpr std::string_view sysusers_directory = "usr/lib/sysusers.d/";
constexpr std::string_view sysusers_suffix = ".conf";

/// Reads the whole payload, which makes PackageFile check every hash, and keeps
/// the sysusers.d files.
class SysusersCollector final : public package::PayloadSink {
public:
    core::Expected<void> add_directory(const package::ManifestEntry& /*entry*/) override {
        return {};
    }
    core::Expected<void> add_symlink(const package::ManifestEntry& /*entry*/) override {
        return {};
    }

    core::Expected<void> begin_file(const package::ManifestEntry& entry) override {
        collecting_ = is_sysusers_path(entry.path);
        current_.clear();
        return {};
    }

    core::Expected<void> write_file_data(std::span<const std::uint8_t> data) override {
        if (collecting_) {
            current_.append(data.begin(), data.end());
        }
        return {};
    }

    core::Expected<void> end_file(const package::ManifestEntry& entry) override {
        if (collecting_) {
            found_.push_back({.path = entry.path, .text = std::move(current_)});
            current_.clear();
        }
        return {};
    }

    std::vector<SysusersConfig> take() { return std::move(found_); }

private:
    bool collecting_ = false;
    std::string current_;
    std::vector<SysusersConfig> found_;
};

std::unexpected<core::Error> changed(const std::filesystem::path& file) {
    return std::unexpected(core::Error(core::ErrorCode::PackageChangedOnDisk, {file.string()}));
}

} // namespace

bool is_sysusers_path(std::string_view path) {
    if (!path.starts_with(sysusers_directory) || !path.ends_with(sysusers_suffix)) {
        return false;
    }
    const std::string_view name = path.substr(sysusers_directory.size());
    return name.size() > sysusers_suffix.size() && name.find('/') == std::string_view::npos;
}

core::Expected<InspectedPackage> inspect_package(const std::filesystem::path& file,
                                                 const std::string& machine) {
    auto opened = package::PackageFile::open(file);
    if (!opened) {
        return std::unexpected(opened.error());
    }
    const std::string& arch = opened->info().arch;
    if (!is_installable_architecture(arch, machine)) {
        return std::unexpected(core::Error(core::ErrorCode::PackageArchitectureMismatch,
                                           {file.string(), arch, machine}));
    }

    SysusersCollector collector;
    if (auto read = opened->read_payload(collector); !read) {
        return std::unexpected(read.error());
    }
    return InspectedPackage{.file = file,
                            .info = opened->info(),
                            .manifest = opened->manifest(),
                            .install_script = opened->install_script(),
                            .sysusers = collector.take()};
}

core::Expected<package::PackageFile> reopen_package(const InspectedPackage& package) {
    auto opened = package::PackageFile::open(package.file);
    if (!opened) {
        return std::unexpected(opened.error());
    }
    if (package::to_package_info_text(opened->info()) !=
            package::to_package_info_text(package.info) ||
        package::to_manifest_text(opened->manifest()) !=
            package::to_manifest_text(package.manifest) ||
        opened->install_script() != package.install_script) {
        return changed(package.file);
    }
    return opened;
}

} // namespace kpb::transaction

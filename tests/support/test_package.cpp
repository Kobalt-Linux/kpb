// SPDX-License-Identifier: GPL-3.0-or-later
#include "test_package.hpp"

#include <algorithm>
#include <utility>

namespace kpb::tests {

namespace {

std::string package_info_text(const TestPackage& package) {
    std::string text = "format = 1\npkgname = " + package.name + "\npkgver = " + package.version +
                       "\npkgdesc = Test package\narch = " + package.arch +
                       "\nbuilddate = 1764280800\nsize = 0\nlicense = MIT\n";
    for (const std::string& line : package.info_lines) {
        text += line + "\n";
    }
    return text;
}

} // namespace

std::filesystem::path write_test_package(const std::filesystem::path& directory,
                                         const TestPackage& package) {
    std::vector<TestEntry> payload = package.payload;
    std::ranges::sort(payload, {}, &TestEntry::path);

    std::vector<TestEntry> entries = {file_entry(".KPKGINFO", package_info_text(package)),
                                      file_entry(".FILES", manifest_for(payload))};
    if (package.install_script) {
        entries.push_back(file_entry(".INSTALL", *package.install_script));
    }
    entries.insert(entries.end(), payload.begin(), payload.end());

    const std::filesystem::path file =
        directory / (package.name + "-" + package.version + ".kpkg.tar.zst");
    write_test_archive(file, entries);
    return file;
}

TestEntry owned_file_entry(std::string path, std::string content, std::string owner,
                           std::string group, std::uint32_t mode) {
    TestEntry entry = file_entry(std::move(path), std::move(content), mode);
    entry.owner = std::move(owner);
    entry.group = std::move(group);
    return entry;
}

} // namespace kpb::tests

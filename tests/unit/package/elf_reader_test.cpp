// SPDX-License-Identifier: GPL-3.0-or-later
#include "package/elf_reader.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "elf_builder.hpp"
#include "temporary_directory.hpp"

using kpb::package::ElfInfo;
using kpb::package::ElfKind;
using kpb::package::read_elf_info;
using kpb::tests::ElfSpec;

namespace {

std::filesystem::path write_file(const kpb::tests::TemporaryDirectory& directory,
                                 const std::string& contents) {
    const auto file = directory.path() / "binary";
    std::ofstream(file, std::ios::binary) << contents;
    return file;
}

/// Reads a file that must be ELF; the test fails otherwise.
ElfInfo read_as_elf(const std::filesystem::path& file) {
    const auto info = read_elf_info(file).value();
    if (!info) {
        throw std::runtime_error("not read as ELF: " + file.string());
    }
    return *info;
}

ElfInfo read_built(const ElfSpec& spec) {
    const kpb::tests::TemporaryDirectory directory;
    return read_as_elf(write_file(directory, kpb::tests::build_elf(spec)));
}

} // namespace

TEST_CASE("a shared library gives its soname and dependencies", "[package]") {
    const ElfInfo info =
        read_built(kpb::tests::shared_library("libfoo.so.1", {"libc.so.6", "libm.so.6"}));
    CHECK(info.kind == ElfKind::SharedLibrary);
    CHECK(info.soname == "libfoo.so.1");
    CHECK(info.needed == std::vector<std::string>{"libc.so.6", "libm.so.6"});
}

TEST_CASE("a position-independent executable is an executable", "[package]") {
    const ElfInfo info = read_built(kpb::tests::pie_executable({"libc.so.6"}));
    CHECK(info.kind == ElfKind::Executable);
    CHECK_FALSE(info.soname);
}

TEST_CASE("32-bit big-endian files are read too", "[package]") {
    ElfSpec spec = kpb::tests::shared_library("libbe.so.2", {"libc.so.6"});
    spec.is_64_bit = false;
    spec.is_little_endian = false;
    const ElfInfo info = read_built(spec);
    CHECK(info.kind == ElfKind::SharedLibrary);
    CHECK(info.soname == "libbe.so.2");
    CHECK(info.needed == std::vector<std::string>{"libc.so.6"});
}

TEST_CASE("ET_EXEC is an executable", "[package]") {
    ElfSpec spec = kpb::tests::pie_executable({});
    spec.type = 2;
    CHECK(read_built(spec).kind == ElfKind::Executable);
}

TEST_CASE("a file that is not ELF gives nothing", "[package]") {
    const kpb::tests::TemporaryDirectory directory;
    const auto info = read_elf_info(write_file(directory, "#!/bin/sh\necho hello\n"));
    REQUIRE(info);
    CHECK_FALSE(*info);
}

TEST_CASE("a malformed ELF is reported as Other without dependencies", "[package]") {
    const kpb::tests::TemporaryDirectory directory;
    std::string truncated =
        kpb::tests::build_elf(kpb::tests::shared_library("libx.so", {"liby.so"}));
    truncated.resize(80);
    const ElfInfo info = read_as_elf(write_file(directory, truncated));
    CHECK(info.kind == ElfKind::Other);
    CHECK(info.needed.empty());
}

TEST_CASE("a real executable is read", "[package]") {
    const ElfInfo info = read_as_elf("/proc/self/exe");
    CHECK(info.kind == ElfKind::Executable);
    CHECK(std::ranges::find(info.needed, "libc.so.6") != info.needed.end());
}

// SPDX-License-Identifier: GPL-3.0-or-later
#include "config/config_file.hpp"

#include <cerrno>
#include <fstream>
#include <iterator>
#include <system_error>

namespace kpb::config {

core::Expected<std::optional<std::string>> read_config_file(const std::filesystem::path& file) {
    std::error_code error;
    if (!std::filesystem::exists(file, error)) {
        if (error) {
            return std::unexpected(core::Error(core::ErrorCode::FileReadFailed,
                                               {file.string(), std::to_string(error.value())}));
        }
        return std::nullopt;
    }
    std::ifstream stream(file, std::ios::binary);
    std::string text{std::istreambuf_iterator<char>(stream), {}};
    if (stream.bad() || !stream.is_open()) {
        return std::unexpected(
            core::Error(core::ErrorCode::FileReadFailed, {file.string(), std::to_string(errno)}));
    }
    return text;
}

} // namespace kpb::config

// SPDX-License-Identifier: GPL-3.0-or-later
#include "build/build_result_codec.hpp"

#include <optional>
#include <vector>

#include "core/number_parsing.hpp"

namespace kpb::build {

namespace {

// Items end with NUL: "ok", file, warnings...; or "error", one diagnostic.
// A diagnostic is its numeric code, the number of parameters, then each one.
constexpr std::string_view success_tag = "ok";
constexpr std::string_view failure_tag = "error";

void put(std::string& bytes, std::string_view item) {
    bytes.append(item);
    bytes.push_back('\0');
}

template <typename Diagnostic>
void put_diagnostic(std::string& bytes, const Diagnostic& value) {
    put(bytes, std::to_string(static_cast<unsigned>(value.code())));
    put(bytes, std::to_string(value.params().size()));
    for (const std::string& param : value.params()) {
        put(bytes, param);
    }
}

/// Reads the items back; every method returns nothing once the bytes run out.
class ItemReader {
public:
    explicit ItemReader(std::string_view bytes) : rest_(bytes) {}

    [[nodiscard]] bool at_end() const noexcept { return rest_.empty(); }

    std::optional<std::string> text() {
        const auto end = rest_.find('\0');
        if (end == std::string_view::npos) {
            return std::nullopt;
        }
        std::string item(rest_.substr(0, end));
        rest_.remove_prefix(end + 1);
        return item;
    }

    std::optional<std::uint64_t> number() {
        const auto item = text();
        return item ? core::parse_decimal_uint64(*item) : std::nullopt;
    }

    /// A code and its parameters.
    template <typename Diagnostic, typename Code>
    std::optional<Diagnostic> diagnostic() {
        const auto code = number();
        const auto count = number();
        if (!code || !count || *code > 255) {
            return std::nullopt;
        }
        std::vector<std::string> params;
        for (std::uint64_t index = 0; index < *count; ++index) {
            auto param = text();
            if (!param) {
                return std::nullopt;
            }
            params.push_back(std::move(*param));
        }
        return Diagnostic(static_cast<Code>(*code), std::move(params));
    }

private:
    std::string_view rest_;
};

std::unexpected<core::Error> worker_failed() {
    return std::unexpected(core::Error(core::ErrorCode::BuildWorkerFailed));
}

core::Expected<BuiltPackage> decode_success(ItemReader& reader) {
    const auto file = reader.text();
    const auto count = reader.number();
    if (!file || !count) {
        return worker_failed();
    }
    BuiltPackage built{.file = *file, .warnings = {}};
    for (std::uint64_t index = 0; index < *count; ++index) {
        auto warning = reader.diagnostic<core::Warning, core::WarningCode>();
        if (!warning) {
            return worker_failed();
        }
        built.warnings.push_back(std::move(*warning));
    }
    return built;
}

} // namespace

std::string encode_build_result(const core::Expected<BuiltPackage>& result) {
    std::string bytes;
    if (!result) {
        put(bytes, failure_tag);
        put_diagnostic(bytes, result.error());
        return bytes;
    }
    put(bytes, success_tag);
    put(bytes, result->file.string());
    put(bytes, std::to_string(result->warnings.size()));
    for (const core::Warning& warning : result->warnings) {
        put_diagnostic(bytes, warning);
    }
    return bytes;
}

core::Expected<BuiltPackage> decode_build_result(std::string_view bytes) {
    ItemReader reader(bytes);
    const auto tag = reader.text();
    core::Expected<BuiltPackage> result = worker_failed();
    if (tag == success_tag) {
        result = decode_success(reader);
    } else if (tag == failure_tag) {
        auto error = reader.diagnostic<core::Error, core::ErrorCode>();
        result = error ? core::Expected<BuiltPackage>(std::unexpected(std::move(*error)))
                       : worker_failed();
    }
    if (!reader.at_end()) {
        return worker_failed();
    }
    return result;
}

} // namespace kpb::build

// SPDX-License-Identifier: GPL-3.0-or-later
#include "recipe/dump_parser.hpp"

#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "core/number_parsing.hpp"

namespace kpb::recipe {

namespace {

constexpr std::string_view functions_record = "functions";
constexpr std::string_view string_marker = "-";

/// Hands out the NUL-terminated items of the output one by one.
class ItemReader {
public:
    explicit ItemReader(std::string_view output) : rest_(output) {}

    [[nodiscard]] bool at_end() const noexcept { return rest_.empty(); }

    /// The next item, or nothing if the output ends without its NUL.
    std::optional<std::string_view> next() noexcept {
        const auto end = rest_.find('\0');
        if (end == std::string_view::npos) {
            return std::nullopt;
        }
        const std::string_view item = rest_.substr(0, end);
        rest_.remove_prefix(end + 1);
        return item;
    }

    /// The next `count` items, or nothing if the output ends first.
    std::optional<std::vector<std::string>> next(std::uint64_t count) {
        std::vector<std::string> items;
        for (std::uint64_t index = 0; index < count; ++index) {
            const auto item = next();
            if (!item) {
                return std::nullopt;
            }
            items.emplace_back(*item);
        }
        return items;
    }

private:
    std::string_view rest_;
};

std::unexpected<core::Error> invalid_dump() {
    return std::unexpected(core::Error(core::ErrorCode::RecipeInvalidDump));
}

/// The values after a name: "- value" or "count values...".
std::optional<DumpedVariable> read_values(ItemReader& reader) {
    const auto kind = reader.next();
    if (!kind) {
        return std::nullopt;
    }
    if (*kind == string_marker) {
        auto value = reader.next(1);
        if (!value) {
            return std::nullopt;
        }
        return DumpedVariable{.is_array = false, .values = std::move(*value)};
    }
    const auto count = core::parse_decimal_uint64(*kind);
    if (!count) {
        return std::nullopt;
    }
    auto values = reader.next(*count);
    if (!values) {
        return std::nullopt;
    }
    return DumpedVariable{.is_array = true, .values = std::move(*values)};
}

} // namespace

core::Expected<RecipeDump> parse_recipe_dump(std::string_view output) {
    RecipeDump dump;
    bool functions_seen = false;
    ItemReader reader(output);

    while (!reader.at_end()) {
        const auto name = reader.next();
        if (!name || name->empty()) {
            return invalid_dump();
        }
        auto variable = read_values(reader);
        if (!variable) {
            return invalid_dump();
        }

        if (*name == functions_record) {
            if (functions_seen || !variable->is_array) {
                return invalid_dump();
            }
            functions_seen = true;
            dump.functions.insert(variable->values.begin(), variable->values.end());
            continue;
        }
        if (!dump.variables.emplace(std::string(*name), std::move(*variable)).second) {
            return invalid_dump();
        }
    }

    if (!functions_seen) {
        return invalid_dump();
    }
    return dump;
}

} // namespace kpb::recipe

// SPDX-License-Identifier: GPL-3.0-or-later
#include "recipe/recipe_validation.hpp"

#include <algorithm>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "core/number_parsing.hpp"
#include "package/field_rules.hpp"
#include "recipe/attribute_list.hpp"
#include "recipe/option_list.hpp"
#include "recipe/recipe_errors.hpp"
#include "recipe/recipe_file_name.hpp"
#include "recipe/source_list.hpp"
#include "version/constraint_operator.hpp"
#include "version/name_rules.hpp"
#include "version/pkgver_rules.hpp"

namespace kpb::recipe {

namespace {

constexpr std::string_view any_architecture = "any";

std::unexpected<core::Error> missing(std::string_view variable) {
    return std::unexpected(
        core::Error(core::ErrorCode::RecipeMissingVariable, {std::string(variable)}));
}

std::unexpected<core::Error> wrong_type(std::string_view variable, std::string_view expected) {
    return std::unexpected(core::Error(core::ErrorCode::RecipeWrongType,
                                       {std::string(variable), std::string(expected)}));
}

/// Typed access to the dumped variables.
class Variables {
public:
    explicit Variables(const RecipeDump& dump) : dump_(dump) {}

    [[nodiscard]] core::Expected<std::optional<std::string>>
    optional_string(std::string_view name) const {
        const auto found = dump_.variables.find(name);
        if (found == dump_.variables.end()) {
            return std::nullopt;
        }
        if (found->second.is_array) {
            return wrong_type(name, "string");
        }
        return found->second.values.front();
    }

    [[nodiscard]] core::Expected<std::string> string(std::string_view name) const {
        auto value = optional_string(name);
        if (!value) {
            return std::unexpected(value.error());
        }
        if (!*value) {
            return missing(name);
        }
        return std::move(**value);
    }

    /// An array that may be absent or empty.
    [[nodiscard]] core::Expected<std::span<const std::string>>
    array(std::string_view name) const {
        const auto found = dump_.variables.find(name);
        if (found == dump_.variables.end()) {
            return std::span<const std::string>{};
        }
        if (!found->second.is_array) {
            return wrong_type(name, "array");
        }
        return std::span<const std::string>(found->second.values);
    }

    /// An array with at least one value.
    [[nodiscard]] core::Expected<std::span<const std::string>>
    required_array(std::string_view name) const {
        auto values = array(name);
        if (values && values->empty()) {
            return missing(name);
        }
        return values;
    }

private:
    const RecipeDump& dump_;
};

core::Expected<std::string> single_line(const Variables& variables, std::string_view name) {
    auto text = variables.string(name);
    if (text && !package::is_valid_single_line_text(*text)) {
        return invalid_value(name, *text);
    }
    return text;
}

core::Expected<std::optional<std::string>> optional_single_line(const Variables& variables,
                                                                std::string_view name) {
    auto text = variables.optional_string(name);
    if (text && *text && !package::is_valid_single_line_text(**text)) {
        return invalid_value(name, **text);
    }
    return text;
}

/// pkgver, pkgrel and epoch, checked one by one so that errors name the variable.
core::Expected<version::Version> read_version(const Variables& variables) {
    const auto pkgver = variables.string("pkgver");
    const auto pkgrel = variables.string("pkgrel");
    const auto epoch = variables.optional_string("epoch");
    if (!pkgver) {
        return std::unexpected(pkgver.error());
    }
    if (!pkgrel) {
        return std::unexpected(pkgrel.error());
    }
    if (!epoch) {
        return std::unexpected(epoch.error());
    }
    if (!version::is_valid_pkgver(*pkgver)) {
        return invalid_value("pkgver", *pkgver);
    }
    const auto release = core::parse_decimal_uint64(*pkgrel);
    if (!release || *release == 0) {
        return invalid_value("pkgrel", *pkgrel);
    }
    if (*epoch && !core::parse_decimal_uint64(**epoch)) {
        return invalid_value("epoch", **epoch);
    }

    const std::string text = (*epoch ? **epoch + ":" : std::string{}) + *pkgver + "-" + *pkgrel;
    auto version = version::Version::parse(text, version::PkgrelPolicy::Required);
    if (!version) {
        return invalid_value("pkgrel", *pkgrel);
    }
    return version;
}

core::Expected<std::vector<version::Constraint>> read_constraints(const Variables& variables,
                                                                  std::string_view name) {
    const auto values = variables.array(name);
    if (!values) {
        return std::unexpected(values.error());
    }
    std::vector<version::Constraint> constraints;
    constraints.reserve(values->size());
    for (const std::string& value : *values) {
        auto constraint = version::Constraint::parse(value);
        if (!constraint) {
            return invalid_value(name, value);
        }
        constraints.push_back(std::move(*constraint));
    }
    return constraints;
}

/// A provides entry names one version or none (D55).
core::Expected<std::vector<version::Constraint>> read_provides(const Variables& variables) {
    auto provides = read_constraints(variables, "provides");
    if (!provides) {
        return provides;
    }
    for (const version::Constraint& provide : *provides) {
        if (provide.op() && *provide.op() != version::ConstraintOperator::Equal) {
            return invalid_value("provides", provide.to_string());
        }
    }
    return provides;
}

core::Expected<std::vector<package::OptionalDependency>>
read_optdepends(const Variables& variables) {
    constexpr std::string_view separator = ": ";
    const auto values = variables.array("optdepends");
    if (!values) {
        return std::unexpected(values.error());
    }
    std::vector<package::OptionalDependency> optdepends;
    optdepends.reserve(values->size());
    for (const std::string& value : *values) {
        const auto split = value.find(separator);
        if (split == std::string::npos) {
            return invalid_value("optdepends", value);
        }
        std::string name = value.substr(0, split);
        std::string reason = value.substr(split + separator.size());
        if (!version::is_valid_relation_name(name) || !package::is_valid_single_line_text(reason)) {
            return invalid_value("optdepends", value);
        }
        optdepends.push_back({.name = std::move(name), .reason = std::move(reason)});
    }
    return optdepends;
}

/// Each value must pass `rule`; the result is a copy of the array.
core::Expected<std::vector<std::string>> read_checked(core::Expected<std::span<const std::string>> values,
                                                      std::string_view name,
                                                      bool (*rule)(std::string_view) noexcept) {
    if (!values) {
        return std::unexpected(values.error());
    }
    for (const std::string& value : *values) {
        if (!rule(value)) {
            return invalid_value(name, value);
        }
    }
    return std::vector<std::string>(values->begin(), values->end());
}

/// "any" alone, or a list that includes the machine (D122).
core::Expected<std::string> read_arch(const Variables& variables, std::string_view machine) {
    const auto values = read_checked(variables.required_array("arch"), "arch",
                                     package::is_valid_arch);
    if (!values) {
        return std::unexpected(values.error());
    }
    const bool has_any = std::ranges::contains(*values, any_architecture);
    if (has_any && values->size() > 1) {
        return invalid_value("arch", any_architecture);
    }
    if (has_any) {
        return std::string(any_architecture);
    }
    if (!std::ranges::contains(*values, machine)) {
        return std::unexpected(
            core::Error(core::ErrorCode::RecipeArchitectureMismatch, {std::string(machine)}));
    }
    return std::string(machine);
}

core::Expected<std::optional<std::string>> read_install(const Variables& variables,
                                                        const std::filesystem::path& directory) {
    auto install = variables.optional_string("install");
    if (install && *install && !is_recipe_file(directory, **install)) {
        return std::unexpected(
            core::Error(core::ErrorCode::RecipeMissingFile, {"install", **install}));
    }
    return install;
}

core::Expected<std::vector<SourceEntry>> read_source_lists(const Variables& variables,
                                                           const std::filesystem::path& directory) {
    const auto sources = variables.array("source");
    const auto sha256sums = variables.array("sha256sums");
    const auto noextract = variables.array("noextract");
    for (const auto* list : {&sources, &sha256sums, &noextract}) {
        if (!*list) {
            return std::unexpected(list->error());
        }
    }
    return read_sources({.sources = *sources, .sha256sums = *sha256sums, .noextract = *noextract},
                        directory);
}

core::Expected<RecipeFunctions> read_functions(const RecipeDump& dump) {
    if (!dump.functions.contains("package")) {
        return std::unexpected(core::Error(core::ErrorCode::RecipeMissingPackageFunction));
    }
    return RecipeFunctions{.prepare = dump.functions.contains("prepare"),
                           .build = dump.functions.contains("build"),
                           .check = dump.functions.contains("check")};
}

/// Collects the first error of a sequence of reads, so that validate_recipe()
/// reads as a list of fields.
class FirstError {
public:
    template <typename T> T take(core::Expected<T> value) {
        if (!value) {
            if (!error_) {
                error_ = std::move(value.error());
            }
            return T{};
        }
        return std::move(*value);
    }

    [[nodiscard]] const std::optional<core::Error>& error() const noexcept { return error_; }

private:
    std::optional<core::Error> error_;
};

} // namespace

core::Expected<Recipe> validate_recipe(const RecipeDump& dump, const RecipeContext& context) {
    const Variables variables(dump);

    auto pkgname = variables.string("pkgname");
    if (pkgname && !version::is_valid_package_name(*pkgname)) {
        return invalid_value("pkgname", *pkgname);
    }
    if (!pkgname) {
        return std::unexpected(pkgname.error());
    }
    auto version = read_version(variables);
    if (!version) {
        return std::unexpected(version.error());
    }

    FirstError errors;
    Recipe recipe{
        .pkgname = std::move(*pkgname),
        .version = std::move(*version),
        .pkgdesc = errors.take(single_line(variables, "pkgdesc")),
        .url = errors.take(optional_single_line(variables, "url")),
        .licenses = errors.take(read_checked(variables.required_array("license"), "license",
                                             package::is_valid_license_id)),
        .arch = errors.take(read_arch(variables, context.machine)),
        .depends = errors.take(read_constraints(variables, "depends")),
        .makedepends = errors.take(read_constraints(variables, "makedepends")),
        .checkdepends = errors.take(read_constraints(variables, "checkdepends")),
        .optdepends = errors.take(read_optdepends(variables)),
        .provides = errors.take(read_provides(variables)),
        .conflicts = errors.take(read_constraints(variables, "conflicts")),
        .replaces = errors.take(read_constraints(variables, "replaces")),
        .backups = errors.take(read_checked(variables.array("backup"), "backup",
                                            package::is_valid_package_path)),
        .sources = errors.take(read_source_lists(variables, context.recipe_directory)),
        .options = errors.take(variables.array("options").and_then(read_options)),
        .install = errors.take(read_install(variables, context.recipe_directory)),
        .attributes = errors.take(variables.array("attrs").and_then(read_attributes)),
        .functions = errors.take(read_functions(dump)),
    };
    if (errors.error()) {
        return std::unexpected(*errors.error());
    }
    return recipe;
}

} // namespace kpb::recipe

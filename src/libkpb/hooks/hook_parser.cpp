// SPDX-License-Identifier: GPL-3.0-or-later
#include "hooks/hook_parser.hpp"

#include <optional>
#include <set>
#include <string>
#include <utility>

#include "core/text_lines.hpp"
#include "hooks/command_line.hpp"

namespace kpb::hooks {

namespace {

enum class Section : std::uint8_t { None, Trigger, Action };

/// One "key = value" line of a section.
struct Assignment {
    std::string_view key;
    std::string_view value;
    std::size_t line;
};

std::string_view trimmed(std::string_view text) noexcept {
    const std::size_t first = text.find_first_not_of(" \t");
    if (first == std::string_view::npos) {
        return {};
    }
    const std::size_t last = text.find_last_not_of(" \t");
    return text.substr(first, last - first + 1);
}

std::optional<HookOperation> operation_from(std::string_view text) noexcept {
    if (text == "Install") {
        return HookOperation::Install;
    }
    if (text == "Upgrade") {
        return HookOperation::Upgrade;
    }
    if (text == "Remove") {
        return HookOperation::Remove;
    }
    return std::nullopt;
}

std::optional<HookTriggerType> trigger_type_from(std::string_view text) noexcept {
    if (text == "Path") {
        return HookTriggerType::Path;
    }
    if (text == "Package") {
        return HookTriggerType::Package;
    }
    return std::nullopt;
}

std::optional<HookTiming> timing_from(std::string_view text) noexcept {
    if (text == "PreTransaction") {
        return HookTiming::PreTransaction;
    }
    if (text == "PostTransaction") {
        return HookTiming::PostTransaction;
    }
    return std::nullopt;
}

/// Reads one .hook file line by line, collecting what it declares.
class HookReader {
public:
    explicit HookReader(std::string_view file_name) : file_name_(file_name) {
        hook_.name = std::string(file_name);
    }

    core::Expected<void> read_line(std::string_view raw, std::size_t line) {
        const std::string_view text = trimmed(raw);
        if (text.empty() || text.starts_with('#')) {
            return {};
        }
        if (text.starts_with('[')) {
            return read_section(text, line);
        }
        const std::size_t equals = text.find('=');
        if (equals == std::string_view::npos) {
            return read_flag(text, line);
        }
        return read_key({.key = trimmed(text.substr(0, equals)),
                         .value = trimmed(text.substr(equals + 1)),
                         .line = line});
    }

    core::Expected<Hook> finish() && {
        if (hook_.triggers.empty()) {
            return missing("Trigger");
        }
        for (const HookTrigger& trigger : hook_.triggers) {
            if (auto complete = check_trigger(trigger); !complete) {
                return std::unexpected(complete.error());
            }
        }
        if (!seen_action_) {
            return missing("Action");
        }
        if (!seen_.contains("When")) {
            return missing("When");
        }
        if (hook_.command.empty()) {
            return missing("Exec");
        }
        // AbortOnFail is defined only for PreTransaction hooks (D100).
        if (hook_.abort_on_fail && hook_.timing == HookTiming::PostTransaction) {
            return invalid_field(abort_on_fail_line_, "AbortOnFail");
        }
        return std::move(hook_);
    }

private:
    core::Expected<void> read_section(std::string_view text, std::size_t line) {
        if (text == "[Trigger]") {
            section_ = Section::Trigger;
            hook_.triggers.emplace_back();
            trigger_has_type_.push_back(false);
            return {};
        }
        if (text == "[Action]" && !seen_action_) {
            section_ = Section::Action;
            seen_action_ = true;
            return {};
        }
        return invalid_line(line); // unknown or repeated section
    }

    core::Expected<void> read_flag(std::string_view key, std::size_t line) {
        if (section_ != Section::Action) {
            return invalid_line(line);
        }
        if (key == "AbortOnFail" && !hook_.abort_on_fail) {
            hook_.abort_on_fail = true;
            abort_on_fail_line_ = line;
            return {};
        }
        if (key == "NeedsTargets" && !hook_.needs_targets) {
            hook_.needs_targets = true;
            return {};
        }
        return invalid_field(line, key);
    }

    core::Expected<void> read_key(const Assignment& assignment) {
        if (assignment.key.empty() || assignment.value.empty()) {
            return invalid_line(assignment.line);
        }
        switch (section_) {
        case Section::Trigger:
            return read_trigger_key(assignment);
        case Section::Action:
            return read_action_key(assignment);
        case Section::None:
            break;
        }
        return invalid_line(assignment.line);
    }

    core::Expected<void> read_trigger_key(const Assignment& assignment) {
        const auto [key, value, line] = assignment;
        HookTrigger& trigger = hook_.triggers.back();
        if (key == "Type" && !trigger_has_type_.back()) {
            const auto type = trigger_type_from(value);
            if (!type) {
                return invalid_field(line, key);
            }
            trigger.type = *type;
            trigger_has_type_.back() = true;
            return {};
        }
        if (key == "Operation") {
            const auto operation = operation_from(value);
            if (!operation) {
                return invalid_field(line, key);
            }
            trigger.operations.push_back(*operation);
            return {};
        }
        if (key == "Target") {
            trigger.targets.emplace_back(value);
            return {};
        }
        return invalid_field(line, key);
    }

    core::Expected<void> read_action_key(const Assignment& assignment) {
        const auto [key, value, line] = assignment;
        if (key == "Depends") {
            hook_.depends.emplace_back(value);
            return {};
        }
        if (!seen_.insert(std::string(key)).second) {
            return invalid_field(line, key); // single-valued key repeated
        }
        if (key == "Description") {
            hook_.description = std::string(value);
            return {};
        }
        if (key == "When") {
            const auto timing = timing_from(value);
            if (!timing) {
                return invalid_field(line, key);
            }
            hook_.timing = *timing;
            return {};
        }
        if (key == "Exec") {
            auto command = split_command_line(value);
            // The program is always given by absolute path (D56).
            if (!command || command->empty() || !command->front().starts_with('/')) {
                return invalid_field(line, key);
            }
            hook_.command = std::move(*command);
            return {};
        }
        return invalid_field(line, key);
    }

    [[nodiscard]] core::Expected<void> check_trigger(const HookTrigger& trigger) const {
        const auto index = static_cast<std::size_t>(&trigger - hook_.triggers.data());
        if (!trigger_has_type_.at(index)) {
            return missing("Type");
        }
        if (trigger.operations.empty()) {
            return missing("Operation");
        }
        if (trigger.targets.empty()) {
            return missing("Target");
        }
        return {};
    }

    [[nodiscard]] std::unexpected<core::Error> invalid_line(std::size_t line) const {
        return std::unexpected(core::Error(core::ErrorCode::HookInvalidLine,
                                           {std::string(file_name_), std::to_string(line)}));
    }
    [[nodiscard]] std::unexpected<core::Error> invalid_field(std::size_t line,
                                                             std::string_view key) const {
        return std::unexpected(
            core::Error(core::ErrorCode::HookInvalidField,
                        {std::string(file_name_), std::to_string(line), std::string(key)}));
    }
    [[nodiscard]] std::unexpected<core::Error> missing(std::string_view field) const {
        return std::unexpected(core::Error(core::ErrorCode::HookMissingField,
                                           {std::string(file_name_), std::string(field)}));
    }

    std::string_view file_name_;
    Hook hook_;
    Section section_ = Section::None;
    bool seen_action_ = false;
    std::vector<bool> trigger_has_type_; ///< One entry per trigger, in order.
    std::set<std::string, std::less<>> seen_;
    std::size_t abort_on_fail_line_ = 0;
};

} // namespace

core::Expected<Hook> parse_hook(const HookSource& source) {
    HookReader reader(source.file_name);
    const std::vector<std::string_view> lines = core::split_lines(source.text);
    for (std::size_t index = 0; index < lines.size(); ++index) {
        if (auto read = reader.read_line(lines[index], index + 1); !read) {
            return std::unexpected(read.error());
        }
    }
    return std::move(reader).finish();
}

} // namespace kpb::hooks

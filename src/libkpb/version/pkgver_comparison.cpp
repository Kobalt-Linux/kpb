// SPDX-License-Identifier: GPL-3.0-or-later
#include "version/pkgver_comparison.hpp"

#include <cstddef>
#include <cstdint>

#include "core/ascii.hpp"

namespace kpb::version {

namespace {

enum class SegmentKind : std::uint8_t { Numeric, Alphabetic };

/// Reads a pkgver from left to right, one separator run or segment at a time.
class SegmentReader {
public:
    explicit SegmentReader(std::string_view text) : text_(text) {}

    [[nodiscard]] bool at_end() const noexcept { return position_ >= text_.size(); }

    /// The next character, or '\0' at the end.
    [[nodiscard]] char peek() const noexcept { return at_end() ? '\0' : text_[position_]; }

    /// Skips separators and returns how many were skipped.
    std::size_t skip_separators() noexcept {
        const std::size_t start = position_;
        while (!at_end() && !core::is_ascii_alnum(text_[position_])) {
            ++position_;
        }
        return position_ - start;
    }

    /// Takes the longest run of characters of the given kind (possibly empty).
    std::string_view take_segment(SegmentKind kind) noexcept {
        const std::size_t start = position_;
        while (!at_end() && belongs_to(kind, text_[position_])) {
            ++position_;
        }
        return text_.substr(start, position_ - start);
    }

private:
    static bool belongs_to(SegmentKind kind, char character) noexcept {
        return kind == SegmentKind::Numeric ? core::is_ascii_digit(character)
                                            : core::is_ascii_alpha(character);
    }

    std::string_view text_;
    std::size_t position_ = 0;
};

std::string_view without_leading_zeros(std::string_view digits) noexcept {
    const std::size_t first_significant = digits.find_first_not_of('0');
    return first_significant == std::string_view::npos ? std::string_view{}
                                                       : digits.substr(first_significant);
}

/// Compares by numeric value without converting, so segments of any length work.
std::weak_ordering compare_numeric_segments(std::string_view left, std::string_view right) {
    left = without_leading_zeros(left);
    right = without_leading_zeros(right);
    if (left.size() != right.size()) {
        return left.size() <=> right.size();
    }
    return left <=> right;
}

/// Byte-wise ASCII comparison, case-sensitive ('A' < 'a').
std::weak_ordering compare_alphabetic_segments(std::string_view left, std::string_view right) {
    return left <=> right;
}

/// Decides the order when one version ran out of segments: the longer one is
/// newer, unless what remains starts directly with a letter ("1.0a" < "1.0").
std::weak_ordering compare_remainders(const SegmentReader& left, const SegmentReader& right) {
    if (left.at_end() && right.at_end()) {
        return std::weak_ordering::equivalent;
    }
    const bool left_is_older =
        (left.at_end() && !core::is_ascii_alpha(right.peek())) || core::is_ascii_alpha(left.peek());
    return left_is_older ? std::weak_ordering::less : std::weak_ordering::greater;
}

} // namespace

std::weak_ordering compare_pkgver(std::string_view left, std::string_view right) {
    if (left == right) {
        return std::weak_ordering::equivalent;
    }

    SegmentReader left_reader(left);
    SegmentReader right_reader(right);

    while (!left_reader.at_end() && !right_reader.at_end()) {
        const std::size_t left_separators = left_reader.skip_separators();
        const std::size_t right_separators = right_reader.skip_separators();
        if (left_reader.at_end() || right_reader.at_end()) {
            break;
        }

        // As in pacman (D68), a separator where the other version has none makes it
        // newer: "1.a" > "1a".
        if (left_separators != right_separators) {
            return left_separators <=> right_separators;
        }

        const SegmentKind kind = core::is_ascii_digit(left_reader.peek()) ? SegmentKind::Numeric
                                                                          : SegmentKind::Alphabetic;
        const std::string_view left_segment = left_reader.take_segment(kind);
        const std::string_view right_segment = right_reader.take_segment(kind);

        // The right segment is of the other kind; a numeric segment always wins.
        if (right_segment.empty()) {
            return kind == SegmentKind::Numeric ? std::weak_ordering::greater
                                                : std::weak_ordering::less;
        }

        const std::weak_ordering order =
            kind == SegmentKind::Numeric ? compare_numeric_segments(left_segment, right_segment)
                                         : compare_alphabetic_segments(left_segment, right_segment);
        if (order != std::weak_ordering::equivalent) {
            return order;
        }
    }

    return compare_remainders(left_reader, right_reader);
}

} // namespace kpb::version

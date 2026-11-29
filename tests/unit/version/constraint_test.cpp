// SPDX-License-Identifier: GPL-3.0-or-later
#include "version/constraint.hpp"

#include <string_view>

#include <catch2/catch_test_macros.hpp>

using kpb::core::ErrorCode;
using kpb::version::Constraint;
using kpb::version::ConstraintOperator;
using kpb::version::PkgrelPolicy;
using kpb::version::Version;

namespace {

bool satisfies(std::string_view constraint, std::string_view version) {
    return Constraint::parse(constraint)
        .value()
        .is_satisfied_by(Version::parse(version, PkgrelPolicy::Required).value());
}

} // namespace

TEST_CASE("a bare name has no version requirement", "[version]") {
    const auto constraint = Constraint::parse("glibc");
    REQUIRE(constraint);
    CHECK(constraint->name() == "glibc");
    CHECK_FALSE(constraint->op());
    CHECK_FALSE(constraint->version());
    CHECK(constraint->to_string() == "glibc");
    CHECK(satisfies("glibc", "2.40-1"));
}

TEST_CASE("each operator is recognised", "[version]") {
    CHECK(Constraint::parse("a=1").value().op() == ConstraintOperator::Equal);
    CHECK(Constraint::parse("a<1").value().op() == ConstraintOperator::Less);
    CHECK(Constraint::parse("a<=1").value().op() == ConstraintOperator::LessOrEqual);
    CHECK(Constraint::parse("a>1").value().op() == ConstraintOperator::Greater);
    CHECK(Constraint::parse("a>=1").value().op() == ConstraintOperator::GreaterOrEqual);
}

TEST_CASE("constraints round-trip to text", "[version]") {
    for (const char* text : {"glibc>=2.40", "nome=1.3.1-2", "foo<2.0", "nome>=1:2.0"}) {
        INFO(text);
        CHECK(Constraint::parse(text).value().to_string() == text);
    }
}

TEST_CASE("names with virtual prefixes are accepted", "[version]") {
    CHECK(Constraint::parse("so:libz.so.1").value().name() == "so:libz.so.1");
    CHECK(Constraint::parse("so:libstdc++.so.6").value().name() == "so:libstdc++.so.6");
}

TEST_CASE("operators are evaluated against the candidate", "[version]") {
    CHECK(satisfies("glibc>=2.40", "2.40-3"));
    CHECK(satisfies("glibc>=2.40", "2.41-1"));
    CHECK_FALSE(satisfies("glibc>=2.40", "2.39-9"));
    CHECK(satisfies("foo<2.0", "1.9-1"));
    CHECK_FALSE(satisfies("foo<2.0", "2.0-1"));
    CHECK(satisfies("foo<=2.0", "2.0-5"));
    CHECK(satisfies("foo>1.0", "1.0.1-1"));
}

TEST_CASE("pkgrel counts only when the constraint names one", "[version]") {
    CHECK(satisfies("nome=1.3.1", "1.3.1-7"));
    CHECK(satisfies("nome=1.3.1-2", "1.3.1-2"));
    CHECK_FALSE(satisfies("nome=1.3.1-2", "1.3.1-3"));
}

TEST_CASE("a constraint without epoch means epoch 0", "[version]") {
    // docs/spec/versoes.md: foo>=2.0 is satisfied by 1:0.5.
    CHECK(satisfies("foo>=2.0", "1:0.5-1"));
    CHECK_FALSE(satisfies("foo<2.0", "1:0.5-1"));
}

TEST_CASE("malformed constraints are rejected", "[version]") {
    for (const char* text : {"", ">=1.0", "foo>=", "foo==1.0", "foo=>1.0", "foo bar",
                             "foo>=1.0~rc1", "Foo>=1.0", "so:", "foo>=0:1.0"}) {
        INFO(text);
        const auto constraint = Constraint::parse(text);
        REQUIRE_FALSE(constraint);
        CHECK(constraint.error().code() == ErrorCode::InvalidConstraint);
    }
}

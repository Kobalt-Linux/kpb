# SPDX-License-Identifier: GPL-3.0-or-later
find_package(Catch2 3 REQUIRED)
find_package(LibArchive REQUIRED) # used by tests/support to craft archives
include(Catch)

add_executable(kpb_unit_tests
    support/elf_builder.cpp
    support/temporary_directory.cpp
    support/test_archive.cpp
    support/test_database.cpp
    unit/accounts/account_files_test.cpp
    unit/accounts/account_setup_test.cpp
    unit/accounts/sysusers_application_test.cpp
    unit/accounts/sysusers_parser_test.cpp
    unit/core/account_name_test.cpp
    unit/core/hex_test.cpp
    unit/core/number_parsing_test.cpp
    unit/core/text_lines_test.cpp
    unit/core/utf8_test.cpp
    unit/crypto/sha256_hasher_test.cpp
    unit/fs/atomic_write_test.cpp
    unit/fs/extended_attributes_test.cpp
    unit/hooks/command_line_test.cpp
    unit/hooks/hook_loader_test.cpp
    unit/hooks/hook_matching_test.cpp
    unit/hooks/hook_parser_test.cpp
    unit/hooks/hook_runner_test.cpp
    unit/db/database_directory_test.cpp
    unit/db/database_test.cpp
    unit/db/package_store_test.cpp
    unit/db/schema_migration_test.cpp
    unit/db/transaction_lock_test.cpp
    unit/db/transaction_log_test.cpp
    unit/package/capability_xattr_test.cpp
    unit/package/elf_reader_test.cpp
    unit/package/field_rules_test.cpp
    unit/package/manifest_test.cpp
    unit/package/package_file_test.cpp
    unit/package/package_info_test.cpp
    unit/package/package_root_scanner_test.cpp
    unit/package/package_writer_test.cpp
    unit/package/post_processing_test.cpp
    unit/process/command_test.cpp
    unit/process/process_runner_test.cpp
    unit/version/constraint_test.cpp
    unit/version/name_rules_test.cpp
    unit/version/pkgver_comparison_test.cpp
    unit/version/pkgver_rules_test.cpp
    unit/version/version_comparison_test.cpp
    unit/version/version_test.cpp
)

target_include_directories(kpb_unit_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/support")

target_link_libraries(kpb_unit_tests
    PRIVATE libkpb kpb_warnings LibArchive::LibArchive Catch2::Catch2WithMain)

catch_discover_tests(kpb_unit_tests)

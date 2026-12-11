# SPDX-License-Identifier: GPL-3.0-or-later
find_package(Catch2 3 REQUIRED)
find_package(LibArchive REQUIRED) # used by tests/support to craft archives
include(Catch)

add_executable(kpb_unit_tests
    support/elf_builder.cpp
    support/temporary_directory.cpp
    support/test_archive.cpp
    support/test_database.cpp
    support/test_etc.cpp
    support/test_http_server.cpp
    support/test_package.cpp
    unit/accounts/account_files_test.cpp
    unit/accounts/account_setup_test.cpp
    unit/accounts/sysusers_application_test.cpp
    unit/accounts/sysusers_parser_test.cpp
    unit/build/build_result_codec_test.cpp
    unit/build/package_delivery_test.cpp
    unit/build/recipe_build_test.cpp
    unit/build/recipe_copy_test.cpp
    unit/build/source_preparation_test.cpp
    unit/cli/cli_output_test.cpp
    unit/cli/command_line_test.cpp
    unit/cli/display_text_test.cpp
    unit/cli/escaped_output_test.cpp
    unit/cli/settings_loader_test.cpp
    unit/config/config_test.cpp
    unit/core/account_name_test.cpp
    unit/core/hex_test.cpp
    unit/core/number_parsing_test.cpp
    unit/core/text_lines_test.cpp
    unit/core/utf8_test.cpp
    unit/crypto/sha256_hasher_test.cpp
    unit/fs/atomic_write_test.cpp
    unit/fs/extended_attributes_test.cpp
    unit/fs/tree_removal_test.cpp
    unit/hooks/command_line_test.cpp
    unit/hooks/hook_loader_test.cpp
    unit/hooks/hook_matching_test.cpp
    unit/hooks/hook_parser_test.cpp
    unit/hooks/hook_runner_test.cpp
    unit/fetch/cache_cleaning_test.cpp
    unit/fetch/curl_downloader_test.cpp
    unit/fetch/source_fetcher_test.cpp
    unit/db/database_directory_test.cpp
    unit/db/database_test.cpp
    unit/db/package_store_test.cpp
    unit/db/schema_migration_test.cpp
    unit/db/transaction_lock_test.cpp
    unit/db/transaction_log_test.cpp
    unit/i18n/messages_test.cpp
    unit/package/capability_xattr_test.cpp
    unit/package/elf_reader_test.cpp
    unit/package/field_rules_test.cpp
    unit/package/manifest_test.cpp
    unit/package/package_file_test.cpp
    unit/package/package_info_test.cpp
    unit/package/package_root_scanner_test.cpp
    unit/package/package_writer_test.cpp
    unit/package/post_processing_test.cpp
    unit/process/process_runner_test.cpp
    unit/process/user_switch_test.cpp
    unit/recipe/attribute_list_test.cpp
    unit/recipe/dump_parser_test.cpp
    unit/recipe/option_list_test.cpp
    unit/recipe/recipe_reader_test.cpp
    unit/recipe/recipe_validation_test.cpp
    unit/recipe/source_list_test.cpp
    unit/transaction/backup_decision_test.cpp
    unit/transaction/package_inspection_test.cpp
    unit/transaction/package_order_test.cpp
    unit/transaction/staged_changes_test.cpp
    unit/verify/verify_support_test.cpp
    unit/version/constraint_test.cpp
    unit/version/name_rules_test.cpp
    unit/version/pkgver_comparison_test.cpp
    unit/version/pkgver_rules_test.cpp
    unit/version/version_comparison_test.cpp
    unit/version/version_test.cpp
)

target_include_directories(kpb_unit_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/support")
# The bash helpers are run from the source tree.
target_compile_definitions(kpb_unit_tests PRIVATE KPB_SOURCE_LIBEXEC_DIR="${PROJECT_SOURCE_DIR}/libexec")

target_link_libraries(kpb_unit_tests
    PRIVATE libkpb kpb_cli kpb_warnings LibArchive::LibArchive Catch2::Catch2WithMain)

catch_discover_tests(kpb_unit_tests)

# Transactions chown files to root and chroot, so their tests run as root inside
# a user and mount namespace. Without unshare they are skipped.
add_executable(kpb_integration_tests
    support/temporary_directory.cpp
    support/test_archive.cpp
    support/test_database.cpp
    support/test_package.cpp
    support/test_root.cpp
    integration/build/recipe_build_test.cpp
    integration/cli/cli_test.cpp
    integration/process/leftover_processes_test.cpp
    integration/transaction/install_transaction_test.cpp
    integration/transaction/mark_transaction_test.cpp
    integration/transaction/remove_transaction_test.cpp
    integration/verify/package_verification_test.cpp
)

target_include_directories(kpb_integration_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/support")
target_compile_definitions(kpb_integration_tests
    PRIVATE KPB_SOURCE_LIBEXEC_DIR="${PROJECT_SOURCE_DIR}/libexec")

target_link_libraries(kpb_integration_tests
    PRIVATE libkpb kpb_cli kpb_warnings LibArchive::LibArchive Catch2::Catch2WithMain)

find_program(UNSHARE_PROGRAM unshare)
if(UNSHARE_PROGRAM)
    add_test(NAME kpb_integration_tests
             COMMAND "${CMAKE_CURRENT_SOURCE_DIR}/integration/run-in-namespace.sh"
                     "$<TARGET_FILE:kpb_integration_tests>")
else()
    add_test(NAME kpb_integration_tests COMMAND kpb_integration_tests)
endif()

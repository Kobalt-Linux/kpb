# SPDX-License-Identifier: GPL-3.0-or-later
find_package(CURL REQUIRED)
find_package(LibArchive REQUIRED)
find_package(OpenSSL 3 REQUIRED COMPONENTS Crypto)
find_package(SQLite3 REQUIRED)

# libcap ships no CMake package; find its header and library directly.
find_path(LIBCAP_INCLUDE_DIR sys/capability.h REQUIRED)
find_library(LIBCAP_LIBRARY cap REQUIRED)

# CMake 4 renamed the imported target; 3.28 (D72) only knows the old name.
if(TARGET SQLite3::SQLite3)
    set(KPB_SQLITE_TARGET SQLite3::SQLite3)
else()
    set(KPB_SQLITE_TARGET SQLite::SQLite3)
endif()

add_library(libkpb STATIC
    accounts/account_files.cpp
    accounts/account_files_lock.cpp
    accounts/account_names.cpp
    accounts/account_setup.cpp
    accounts/system_id_ranges.cpp
    accounts/sysusers_application.cpp
    accounts/sysusers_parser.cpp
    build/account_origins.cpp
    build/build_directory.cpp
    build/build_environment.cpp
    build/build_result_codec.cpp
    build/build_steps.cpp
    build/installed_packages.cpp
    build/ownership_handover.cpp
    build/package_delivery.cpp
    build/package_metadata.cpp
    build/package_validation.cpp
    build/phase_runner.cpp
    build/recipe_build.cpp
    build/recipe_copy.cpp
    build/source_archive.cpp
    build/source_preparation.cpp
    config/build_config.cpp
    config/config_file.cpp
    config/config_file_parser.cpp
    config/general_config.cpp
    core/account_name.cpp
    core/error.cpp
    core/hex.cpp
    core/number_parsing.cpp
    core/text_lines.cpp
    core/utf8.cpp
    core/warning.cpp
    crypto/sha256_hasher.cpp
    db/database.cpp
    db/database_directory.cpp
    db/column_codes.cpp
    db/database_paths.cpp
    db/package_record_io.cpp
    db/package_store.cpp
    db/schema.cpp
    db/schema_migration.cpp
    db/sqlite_connection.cpp
    db/sql_transaction.cpp
    db/sqlite_statement.cpp
    db/transaction_lock.cpp
    db/transaction_log.cpp
    fetch/cache_cleaning.cpp
    fetch/curl_downloader.cpp
    fetch/file_checksum.cpp
    fetch/source_fetcher.cpp
    fs/atomic_write.cpp
    fs/extended_attributes.cpp
    fs/file_descriptor.cpp
    fs/file_reader.cpp
    fs/root_directory.cpp
    fs/tree_removal.cpp
    hooks/command_line.cpp
    hooks/hook_loader.cpp
    hooks/hook_matching.cpp
    hooks/hook_parser.cpp
    hooks/hook_runner.cpp
    i18n/error_messages.cpp
    i18n/message_source.cpp
    i18n/translation.cpp
    i18n/warning_messages.cpp
    package/archive_reader.cpp
    package/archive_writer.cpp
    package/attribute_application.cpp
    package/binary_stripping.cpp
    package/build_directory_references.cpp
    package/capability_xattr.cpp
    package/content_removal.cpp
    package/elf_reader.cpp
    package/field_rules.cpp
    package/hardlink_conversion.cpp
    package/library_dependencies.cpp
    package/manifest_parser.cpp
    package/manifest_writer.cpp
    package/package_checks.cpp
    package/package_file.cpp
    package/package_file_name.cpp
    package/package_info_parser.cpp
    package/package_info_writer.cpp
    package/package_root_scanner.cpp
    package/package_writer.cpp
    package/post_processing.cpp
    process/output_pump.cpp
    process/process_runner.cpp
    process/system_environment.cpp
    process/user_switch.cpp
    recipe/attribute_list.cpp
    recipe/dump_parser.cpp
    recipe/option_list.cpp
    recipe/recipe_errors.cpp
    recipe/recipe_file_name.cpp
    recipe/recipe_reader.cpp
    recipe/recipe_validation.cpp
    recipe/source_list.cpp
    transaction/backup_decision.cpp
    transaction/database_checkpoint.cpp
    transaction/dependency_check.cpp
    transaction/dependency_view.cpp
    transaction/disk_hash.cpp
    transaction/file_conflict_check.cpp
    transaction/file_removal.cpp
    transaction/hook_phase.cpp
    transaction/host_architecture.cpp
    transaction/install_script_runner.cpp
    transaction/install_transaction.cpp
    transaction/mark_transaction.cpp
    transaction/owner_resolution.cpp
    transaction/package_inspection.cpp
    transaction/package_order.cpp
    transaction/package_record_builder.cpp
    transaction/package_stager.cpp
    transaction/privileged_file.cpp
    transaction/relation_conversion.cpp
    transaction/remove_transaction.cpp
    transaction/root_sync.cpp
    transaction/staged_changes.cpp
    transaction/transaction_history.cpp
    transaction/transaction_session.cpp
    verify/package_verification.cpp
    verify/path_check.cpp
    version/constraint.cpp
    version/constraint_operator.cpp
    version/name_rules.cpp
    version/pkgver_comparison.cpp
    version/pkgver_rules.cpp
    version/version.cpp
    version/version_comparison.cpp
)

set_target_properties(libkpb PROPERTIES OUTPUT_NAME kpb)

# Headers live next to their sources; includes are written as "module/file.hpp".
target_include_directories(libkpb PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_include_directories(libkpb PRIVATE "${LIBCAP_INCLUDE_DIR}")

# Sent in the User-Agent of downloads.
target_compile_definitions(libkpb PRIVATE KPB_VERSION="${PROJECT_VERSION}")

target_link_libraries(libkpb
    PRIVATE
        kpb_warnings
        ${KPB_SQLITE_TARGET}
        CURL::libcurl
        LibArchive::LibArchive
        OpenSSL::Crypto
        ${LIBCAP_LIBRARY}
)

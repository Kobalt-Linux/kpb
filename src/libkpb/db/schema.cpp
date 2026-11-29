// SPDX-License-Identifier: GPL-3.0-or-later
#include "db/schema.hpp"

#include <array>

namespace kpb::db {

namespace {

// Schema version 1, as written in docs/spec/banco-local.md. Any change to it must
// go through the specification first and then become a new migration.
constexpr std::string_view schema_version_1 = R"sql(
CREATE TABLE packages (
    id             INTEGER PRIMARY KEY,
    name           TEXT NOT NULL UNIQUE,
    epoch          INTEGER NOT NULL DEFAULT 0,
    pkgver         TEXT NOT NULL,
    pkgrel         INTEGER NOT NULL,
    description    TEXT NOT NULL,
    url            TEXT,
    arch           TEXT NOT NULL,
    installed_size INTEGER NOT NULL,
    build_date     INTEGER NOT NULL,
    install_date   INTEGER NOT NULL,
    packager       TEXT,
    reason         TEXT NOT NULL CHECK (reason IN ('explicit', 'dependency')),
    origin         TEXT NOT NULL,
    install_script BLOB
);

CREATE TABLE licenses (
    package_id INTEGER NOT NULL REFERENCES packages(id) ON DELETE CASCADE,
    license    TEXT NOT NULL,
    PRIMARY KEY (package_id, license)
);

CREATE TABLE relations (
    package_id INTEGER NOT NULL REFERENCES packages(id) ON DELETE CASCADE,
    kind       TEXT NOT NULL CHECK (kind IN ('depends','optdepends','provides','conflicts','replaces')),
    name       TEXT NOT NULL,
    op         TEXT CHECK (op IN ('=','<','<=','>','>=')),
    version    TEXT,
    note       TEXT
);
CREATE INDEX relations_by_name ON relations (kind, name);
CREATE INDEX relations_by_pkg  ON relations (package_id);

CREATE TABLE files (
    package_id  INTEGER NOT NULL REFERENCES packages(id) ON DELETE CASCADE,
    path        TEXT NOT NULL UNIQUE,
    type        TEXT NOT NULL CHECK (type IN ('f', 'l')),
    mode        INTEGER NOT NULL,
    owner_name  TEXT NOT NULL,
    group_name  TEXT NOT NULL,
    uid         INTEGER NOT NULL,
    gid         INTEGER NOT NULL,
    caps        TEXT,
    size        INTEGER NOT NULL,
    sha256      BLOB,
    link_target TEXT
);
CREATE INDEX files_by_pkg ON files (package_id);

CREATE TABLE dirs (
    package_id INTEGER NOT NULL REFERENCES packages(id) ON DELETE CASCADE,
    path       TEXT NOT NULL,
    mode       INTEGER NOT NULL,
    owner_name TEXT NOT NULL,
    group_name TEXT NOT NULL,
    uid        INTEGER NOT NULL,
    gid        INTEGER NOT NULL,
    PRIMARY KEY (path, package_id)
);
CREATE INDEX dirs_by_pkg ON dirs (package_id);

CREATE TABLE backups (
    package_id INTEGER NOT NULL REFERENCES packages(id) ON DELETE CASCADE,
    path       TEXT NOT NULL,
    sha256     BLOB NOT NULL,
    PRIMARY KEY (package_id, path)
);

CREATE TABLE transactions (
    id          INTEGER PRIMARY KEY,
    started_at  INTEGER NOT NULL,
    finished_at INTEGER,
    command     TEXT NOT NULL,
    break_deps  INTEGER NOT NULL DEFAULT 0,
    status      TEXT NOT NULL CHECK (status IN ('running', 'done', 'failed'))
);

CREATE TABLE transaction_items (
    transaction_id INTEGER NOT NULL REFERENCES transactions(id) ON DELETE CASCADE,
    action      TEXT NOT NULL CHECK (action IN ('install', 'upgrade', 'reinstall', 'downgrade', 'remove', 'mark')),
    name        TEXT NOT NULL,
    old_version TEXT,
    new_version TEXT,
    old_reason  TEXT,
    new_reason  TEXT
);

CREATE TABLE transaction_hooks (
    transaction_id INTEGER NOT NULL REFERENCES transactions(id) ON DELETE CASCADE,
    hook        TEXT NOT NULL,
    status      TEXT NOT NULL CHECK (status IN ('pending', 'done', 'failed')),
    PRIMARY KEY (transaction_id, hook)
);
)sql";

constexpr std::array<std::string_view, 1> migrations = {schema_version_1};

} // namespace

std::span<const std::string_view> schema_migrations() noexcept {
    return migrations;
}

std::int64_t current_schema_version() noexcept {
    return static_cast<std::int64_t>(migrations.size());
}

} // namespace kpb::db

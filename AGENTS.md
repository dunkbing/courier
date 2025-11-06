# Dear SQL – Agent Guide

This document gives both human developers and autonomous coding agents the essential context required to work effectively on the Dear SQL codebase.

## Project Overview

Dear SQL is a desktop SQL client featuring a GUI for connecting to SQLite, PostgreSQL, MySQL, and Redis databases. It is built in modern C++ (C++20) with ImGui for the UI, SOCI for database abstraction, and platform-specific integrations (Metal/OpenGL, macOS/iOS toolbars). The repository includes a test suite built on GoogleTest.

Key characteristics:
- CMake-based build system (`build/` for generated artifacts).
- External dependencies vendored as git submodules under `external/`.
- Main application target: `dear-sql` producing `DearSQL.app` on macOS.
- Tests: `database_tests` (GoogleTest executable).
- Async operations and UI state handled by custom abstractions in `include/database`.

## Repository Structure (major directories)

```
AGENTS.md                – This guide
CMakeLists.txt           – Global build configuration
include/                 – Public headers (app state, database interfaces, UI components, utilities)
src/                     – Application sources (database backends, UI, utils, platform code)
external/                – Third-party dependencies as submodules (imgui, soci, googletest, etc.)
scripts/                 – Entry-point shell scripts for building & testing
tests/                   – GoogleTest sources for database backends
assets/                  – App icons/resources
build/                   – Generated build files (ignored; created by CMake)
```

Notable modules:
- `include/database/` & `src/database/`: Database abstractions (`BaseDatabaseImpl`, `SQLiteDatabase`, `PostgresDatabase`, `MySQLDatabase`, `RedisDatabase`).
- `include/ui/` & `src/ui/`: ImGui UI components (sidebar, dialogs, hierarchy renderers, tab system).
- `include/utils/logger.hpp` & `src/utils/logger.cpp`: Console logging utility (replaces in-UI log panel).
- `scripts/format`: format the source code.
- `scripts/build`: Builds the application target.
- `scripts/run_tests`: Spins up Dockerized Postgres/MySQL (if needed), sets `DEARSQL_TEST_*` env vars, builds, and runs tests.

## Database Sidebar Hierarchy Visualization

The sidebar hierarchy represents the logical structure of connected database backends, differing slightly by database type.

### **PostgreSQL**

```
Postgres ▾ connection: prod-db.company.com
├─ Databases
│  ├─ app_db ▾
│  │  ├─ Schemas
│  │  │  ├─ public ▾
│  │  │  │  ├─ Tables
│  │  │  │  │  ├─ users
│  │  │  │  │  ├─ orders
│  │  │  │  │  └─ order_items
│  │  │  │  ├─ Views
│  │  │  │  │  ├─ active_users_v
│  │  │  │  │  └─ revenue_daily_v
│  │  │  │  ├─ Sequences
│  │  │  │  │  └─ orders_id_seq
│  │  │  │  ├─ Functions
│  │  │  │  │  └─ calc_tax(rate numeric)
│  │  │  │  └─ Types
│  │  │  │     └─ status_enum
│  │  │  └─ analytics
│  │  │     ├─ Tables
│  │  │     │  └─ events
│  │  │     └─ Views
│  │  │        └─ funnel_steps_v
│  │  └─ Extensions
│  │     ├─ postgis
│  │     └─ pg_stat_statements
│  └─ reporting_db
└─ (other databases…)
```

### **MySQL / MariaDB**

```
MySQL ▾ connection: mysql-prod.internal
├─ Databases
│  ├─ app_db ▾
│  │  ├─ Tables
│  │  │  ├─ users
│  │  │  ├─ orders
│  │  │  └─ order_items
│  │  ├─ Views
│  │  │  └─ active_users_v
│  │  ├─ Routines
│  │  │  ├─ Procedures
│  │  │  │  └─ rebuild_indexes()
│  │  │  └─ Functions
│  │  │     └─ calc_tax(rate decimal)
│  │  ├─ Triggers
│  │  │  └─ orders_before_insert
│  │  └─ Events
│  │     └─ nightly_rollup
│  └─ reporting_db
└─ (other databases…)
```

### **SQLite**

```
SQLite ▾ connection: ~/data/app.db
├─ Tables
│  ├─ users
│  ├─ orders
│  └─ order_items
├─ Views
│  └─ active_users_v
├─ Sequences
│  └─ sqlite_sequence
├─ Indexes
│  ├─ idx_orders_user_id
│  └─ idx_order_items_order_id
└─ Triggers
   └─ orders_updated_at
```

### **Template Overview**

#### PostgreSQL

```
Postgres ▾ connection: <host>
└─ Databases
   └─ <database> ▾
      └─ Schemas
         └─ <schema> ▾
            ├─ Tables
            ├─ Views
            ├─ Sequences
            ├─ Functions
            └─ Types
```

#### MySQL

```
MySQL ▾ connection: <host>
└─ Databases
   └─ <database> ▾
      ├─ Tables
      ├─ Views
      ├─ Routines
      │  ├─ Procedures
      │  └─ Functions
      ├─ Triggers
      └─ Events
```

#### SQLite

```
SQLite ▾ connection: <file path>
├─ Tables
├─ Views
├─ Sequences
├─ Indexes
└─ Triggers
```

## Build & Test Workflow

**Prerequisites**: CMake ≥ 3.23, a C++20 compiler, dependencies for SOCI backends (libpq, mariadb/mysql client), and optionally Docker for integration tests.

1. Configure & build the app:
   ```bash
   ./scripts/build
   ```
   Optional overrides: set `BUILD_DIR`, `CMAKE_GENERATOR`.

2. Run the test suite (requires Docker access unless env vars pre-set):
   ```bash
   ./scripts/run_tests
   ```
   - Automatically launches containers `dearsql-postgres-test` and `dearsql-mysql-test` (images `postgres:15-alpine` and `mysql:8.0` by default).
   - Exports `DEARSQL_TEST_*` variables for both backends.
   - Builds `database_tests` and runs `ctest --tests-regex database_tests`.
   - Stops/removes containers unless `KEEP_TEST_DB_CONTAINERS=1` is set.

   If you have existing services, skip Docker by setting the env vars before running `ctest`. Example:
   ```bash
   export DEARSQL_TEST_PG_HOST=127.0.0.1 ...
   ctest --test-dir build --output-on-failure --tests-regex database_tests
   ```

3. Manual CMake usage (if needed):
   ```bash
   cmake -S . -B build
   cmake --build build --target dear-sql
   cmake --build build --target database_tests
   ctest --test-dir build --output-on-failure
   ```

## Development Practices

### Code Style & Conventions
- C++20 across the codebase; includes `std::format`, ranges, ImGui patterns.
- Headers in `include/`, implementations under `src/`. Prefer `.hpp`/`.cpp`.
- Favor in-code logging via `Logger::debug/info/warn/error` (no GUI log panel).
- UI code uses ImGui thorough style; maintain consistent identifiers/IDs (`###` suffix).
- Database hierarchies rely on stable pointers/IDs; treat shared pointers carefully.
- Be extremely concise.

### Build System
- All targets defined in top-level `CMakeLists.txt`. Tests grouped under `database_tests`.
- External dependencies expected as initialized submodules (`git submodule update --init --recursive`).
- When adding new code requiring libraries/tests, update `CMakeLists.txt` accordingly.
- Keep scripts in `scripts/` in sync with new targets (or update documentation).

### Testing
- Unit/integration tests reside in `tests/` and use GoogleTest (`external/googletest`).
- SQLite tests run without external dependencies.
- PostgreSQL/MySQL tests assume env vars or Docker-managed services.
- Tests should clean up after themselves (drop created tables, etc.).
- Prefer deterministic identifiers via `TestHelpers::makeUniqueIdentifier`.

## Notes for AI Agents

1. **Environment assumptions**:
   - Check whether Docker is accessible before modifying test scripts.
   - Do not hardcode local paths; respect env variables within scripts.
   - When adding integration tests, be mindful of fallback behavior if services unavailable.

2. **Safety/Consistency**:
   - Preserve thread-safety in code touching `std::atomic`, async operations, or UI state.
   - Avoid defaulting to destructive DB operations; tests should use ephemeral tables.
   - When editing UI tree nodes, maintain stable ImGui IDs to avoid collapsing nodes unexpectedly.

3. **Common pitfalls**:
   - Forgetting to add new source files to CMake leads to build failures.
   - SOCI connection pools automatically reuse sessions; avoid unnecessary `reconnect()` calls.
   - Logging macros should not introduce heavy string formatting; prefer `std::format` with caution.
   - If Docker is not permitted in the runtime environment, tests will fail—provide clear messages.

4. **Tooling recommendations**:
   - Use the provided scripts (`scripts/build`, `scripts/run_tests`) for build/test automation.
   - When manipulating Docker containers, clean up resources to prevent conflicts.
   - Leverage `ctest --output-on-failure` for detailed failure messages.

## Maintenance Checklist

Before submitting changes:
- [ ] `./scripts/build` succeeds (or equivalent manual build).
- [ ] `./scripts/run_tests` passes (or `ctest` with env-configured DBs).
- [ ] New sources added to CMake targets.
- [ ] Tests clean up created database objects.
- [ ] Code includes relevant logging for error paths.
- [ ] Documentation updated (README, this AGENTS.md, etc. as relevant).

This guide should be kept up to date alongside structural changes, new scripts, or modifications to build/test flows. Contributions from both humans and agents should ensure consistency so future automation remains reliable.

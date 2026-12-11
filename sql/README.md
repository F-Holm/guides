# SQL

> **Status: planned.** This README lists the dependencies and the planned exercises. The exercises will follow the same layout as the [C guide](../c/README.md), with `.sql` scripts in each `solution/`.

A guide to SQL with PostgreSQL (and SQLite for quick experiments): schema design, queries from the basics to window functions, indexes and query plans, transactions and isolation, security, migrations and backups.

## Dependencies

| Tool | Used for |
|------|----------|
| PostgreSQL ≥ 16 (server, `psql`, `pg_dump`) | the main database |
| `postgresql-contrib` | extensions: `pgcrypto`, `pg_stat_statements` |
| SQLite 3 | a zero-setup database for the first exercises |
| Docker (optional) | running PostgreSQL without installing it |

### Install

**Debian / Ubuntu / WSL2**

```sh
sudo apt update
sudo apt install postgresql postgresql-contrib sqlite3
sudo -u postgres createuser --superuser "$USER" && createdb "$USER"
```

**Fedora**

```sh
sudo dnf install postgresql-server postgresql-contrib sqlite
sudo postgresql-setup --initdb && sudo systemctl enable --now postgresql
sudo -u postgres createuser --superuser "$USER" && createdb "$USER"
```

**macOS** (Homebrew)

```sh
brew install postgresql@17 sqlite
brew services start postgresql@17
```

**With Docker** (any platform; see the [Docker guide](../docker/README.md))

```sh
docker run -d --name pg -e POSTGRES_PASSWORD=dev -p 5432:5432 postgres:17
psql -h localhost -U postgres       # password: dev
```

### Check your setup

```sh
psql --version && sqlite3 --version
psql -c 'select version();'
```

## Planned exercises

| # | Exercise | Topics |
|---|----------|--------|
| 01 | Setup and psql | connecting, `psql` meta-commands, SQLite vs PostgreSQL |
| 02 | Tables and data types | `CREATE TABLE`, types, `NULL`, `ALTER TABLE` |
| 03 | Basic queries | `SELECT`, `INSERT`, `UPDATE`, `DELETE`, `RETURNING` |
| 04 | Filtering and sorting | `WHERE`, `LIKE`, `IN`, `ORDER BY`, `LIMIT`, pagination |
| 05 | Joins | inner, outer, self and cross joins |
| 06 | Aggregation | `GROUP BY`, `HAVING`, aggregate functions |
| 07 | Subqueries and CTEs | correlated subqueries, `WITH`, recursive CTEs |
| 08 | Window functions | `OVER`, `PARTITION BY`, ranking, running totals |
| 09 | Constraints and keys | primary/foreign keys, `UNIQUE`, `CHECK`, cascades |
| 10 | Normalization | normal forms, modeling relationships, when to denormalize |
| 11 | Indexes and query plans | B-tree/GIN indexes, `EXPLAIN ANALYZE` |
| 12 | Transactions and isolation | `BEGIN`/`COMMIT`, isolation levels, anomalies, locking |
| 13 | Views and functions | views, materialized views, PL/pgSQL, triggers |
| 14 | Roles and permissions | roles, `GRANT`, row-level security |
| 15 | Cryptography in the database | password hashing with `pgcrypto`, TLS connections |
| 16 | Debugging and performance | slow-query logging, `pg_stat_statements`, investigating locks |
| 17 | Migrations | versioned schema changes, safe migrations |
| 18 | Backups and restore | `pg_dump`, `pg_restore`, point-in-time recovery concepts |
| 19 | Capstone | design, populate and tune the schema of a real application |

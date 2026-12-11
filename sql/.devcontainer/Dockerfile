# The SQL guide's workspace: PostgreSQL 17's own image, so psql, pg_dump and
# pg_restore match the server exactly, plus SQLite. The server runs in the "db"
# service (see compose.yaml).
FROM postgres:17

ARG USERNAME=dev

RUN apt-get update \
 && export DEBIAN_FRONTEND=noninteractive \
 && apt-get install -y --no-install-recommends \
        sqlite3 git sudo less ca-certificates bash-completion \
 && rm -rf /var/lib/apt/lists/*

RUN useradd --create-home --shell /bin/bash --uid 1000 "$USERNAME" \
 && echo "$USERNAME ALL=(ALL) NOPASSWD:ALL" > "/etc/sudoers.d/$USERNAME" \
 && chmod 0440 "/etc/sudoers.d/$USERNAME" \
 && git config --system --add safe.directory /workspaces/guides

USER $USERNAME

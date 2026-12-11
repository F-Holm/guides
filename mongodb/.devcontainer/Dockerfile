# The MongoDB guide's workspace: MongoDB 8's own image (Ubuntu 24.04), for mongosh and
# the database tools (mongodump, mongorestore, mongoimport) matching the server, plus
# Python and Java for the driver exercise. The server runs in the "db" service.
FROM mongo:8

ARG USERNAME=dev

RUN apt-get update \
 && export DEBIAN_FRONTEND=noninteractive \
 && apt-get install -y --no-install-recommends \
        python3 python3-venv python3-pip openjdk-21-jdk-headless maven \
        git sudo less ca-certificates bash-completion \
 && rm -rf /var/lib/apt/lists/*

# A non-root user with UID 1000 (Ubuntu's default "ubuntu" user is removed to free it).
RUN if id -u ubuntu >/dev/null 2>&1; then userdel --remove ubuntu || true; fi \
 && useradd --create-home --shell /bin/bash --uid 1000 "$USERNAME" \
 && echo "$USERNAME ALL=(ALL) NOPASSWD:ALL" > "/etc/sudoers.d/$USERNAME" \
 && chmod 0440 "/etc/sudoers.d/$USERNAME" \
 && git config --system --add safe.directory /workspaces/guides

USER $USERNAME

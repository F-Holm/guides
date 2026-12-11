# The Python guide's tools: the official Python 3.12 dev container image (Debian),
# plus uv, ruff and mypy.
FROM mcr.microsoft.com/devcontainers/python:3.12

COPY --from=ghcr.io/astral-sh/uv:latest /uv /uvx /usr/local/bin/

RUN apt-get update \
 && export DEBIAN_FRONTEND=noninteractive \
 && apt-get install -y --no-install-recommends openssl netcat-openbsd \
 && rm -rf /var/lib/apt/lists/*

# Command-line tools, isolated from the projects' own environments.
ENV UV_TOOL_DIR=/usr/local/uv-tools UV_TOOL_BIN_DIR=/usr/local/bin
RUN uv tool install ruff && uv tool install mypy

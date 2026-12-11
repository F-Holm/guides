# Docker

> **Status: planned.** This README lists the dependencies and the planned exercises. The exercises will follow the same layout as the [C guide](../c/README.md), with Dockerfiles and Compose files in each `solution/`.

A guide to containers with Docker: images and containers, writing efficient Dockerfiles, multi-stage builds for the languages in this repository, storage and networking, multi-service applications with Compose, secrets, registries, security, and debugging.

## Dependencies

| Tool | Used for |
|------|----------|
| Docker Engine (Linux) or Docker Desktop (macOS, Windows) | building and running containers |
| Docker Compose v2 (`docker compose`) | multi-container applications |
| Buildx | multi-platform builds and build caching |
| `hadolint` | linting Dockerfiles |
| Trivy or Docker Scout | scanning images for vulnerabilities |
| `curl` | testing containerized services |

### Install

**Debian / Ubuntu**

Docker's own repository has the current versions (follow <https://docs.docker.com/engine/install/>), or use the convenience script:

```sh
curl -fsSL https://get.docker.com | sh
sudo usermod -aG docker "$USER"      # log out and in again; this group is root-equivalent
```

**Fedora**

```sh
sudo dnf config-manager addrepo --from-repofile=https://download.docker.com/linux/fedora/docker-ce.repo
sudo dnf install docker-ce docker-ce-cli containerd.io docker-buildx-plugin docker-compose-plugin
sudo systemctl enable --now docker && sudo usermod -aG docker "$USER"
```

**macOS and Windows**

Install Docker Desktop (<https://docs.docker.com/desktop/>), or on macOS: `brew install --cask docker`. On Windows, enable its WSL2 backend.

**Linting and scanning** (all platforms, run as containers)

```sh
docker run --rm -i hadolint/hadolint < Dockerfile
docker run --rm -v /var/run/docker.sock:/var/run/docker.sock aquasec/trivy image <image>
```

### Check your setup

```sh
docker version && docker compose version && docker buildx version
docker run --rm hello-world
```

## Planned exercises

| # | Exercise | Topics |
|---|----------|--------|
| 01 | Images and containers | what a container is, namespaces and cgroups, images vs containers |
| 02 | The docker CLI | `run`, `ps`, `logs`, `exec`, `stop`, `rm`, `images`, `prune` |
| 03 | Writing Dockerfiles | `FROM`, `RUN`, `COPY`, `CMD` vs `ENTRYPOINT`, `.dockerignore` |
| 04 | Layers and caching | layer order, cache mounts, BuildKit |
| 05 | Multi-stage builds | small images for the C, Rust and Java programs of this repository |
| 06 | Volumes and bind mounts | persistent data, permissions, tmpfs |
| 07 | Networking | bridge networks, port publishing, DNS between containers |
| 08 | Docker Compose | a multi-service app with PostgreSQL or MongoDB |
| 09 | Configuration and secrets | environment variables, `.env`, Compose secrets, build secrets |
| 10 | Registries | tagging, pushing, Docker Hub and GHCR, multi-platform images |
| 11 | Security | non-root users, minimal and distroless images, scanning, signing |
| 12 | Healthchecks and logging | `HEALTHCHECK`, restart policies, logging drivers |
| 13 | Debugging | `logs`/`exec`/`inspect`, `docker debug`, failed builds (`--progress=plain`, `--target`), gdb/lldb in a container |
| 14 | Capstone | containerize a TLS server from another guide, with Compose and secrets |

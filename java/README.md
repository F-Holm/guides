# Java

> **Status: planned.** This README lists the dependencies and the planned exercises. The exercises will follow the same layout as the [C guide](../c/README.md), with a Maven project in each `solution/` (and Gradle where noted).

A guide to Java 21 (LTS): the language, the JDK tools, Maven and Gradle, testing with JUnit 5, debugging and profiling, networking, cryptography with the JCA and TLS, and building services with Spring Boot.

## Dependencies

| Tool | Used for |
|------|----------|
| JDK 21 (`javac`, `java`, `jar`, `jshell`) | compiling and running |
| `jdb`, `jcmd`, `jstack`, `jfr` | debugging, thread dumps, Flight Recorder |
| `keytool` | keystores and certificates for TLS |
| Maven ≥ 3.9 | main build tool and dependency management |
| Gradle ≥ 8 | the alternative build tool (exercise 03, and the wrapper elsewhere) |
| Docker | PostgreSQL for the Spring Data exercises |
| `curl` | testing HTTP services |

Libraries (JUnit 5, Mockito, Spring Boot, ...) are downloaded by Maven or Gradle.

### Dev container (recommended)

This unit's [dev container](.devcontainer/devcontainer.json) has every tool above preinstalled, so your machine only needs Docker and VS Code (see [Dev containers](../README.md#dev-containers) in the root README):

1. Open `java/java.code-workspace` in VS Code (**File → Open Workspace from File**).
2. Run **Dev Containers: Reopen in Container** from the command palette. The first build takes a few minutes; later starts are quick.

Notes:

- The image is the official Java 21 dev container (Microsoft Build of OpenJDK, Debian), plus Maven and Gradle.
- PostgreSQL 17 runs in a second container, `db` (user `postgres`, password `dev`, database `guides`). `SPRING_DATASOURCE_URL`, `SPRING_DATASOURCE_USERNAME` and `SPRING_DATASOURCE_PASSWORD` are set, so Spring Boot applications connect to it with no configuration. The data lives in a Docker volume that survives rebuilds.
- Docker is not available inside this container. For the Testcontainers exercise, add the `docker-outside-of-docker` feature, or run those tests on your machine.
- The workspace has launch configurations for the current file and for attaching to a JVM started with `-agentlib:jdwp=transport=dt_socket,server=y,suspend=n,address=*:5005` (exercise 12).

To install the tools on your own machine instead, follow the steps below.

### Install

**Debian / Ubuntu / WSL2**

```sh
sudo apt update
sudo apt install openjdk-21-jdk maven curl zip unzip
curl -s https://get.sdkman.io | bash     # the Debian gradle package is too old
sdk install gradle
```

**Fedora**

```sh
sudo dnf install java-21-openjdk-devel maven curl
curl -s https://get.sdkman.io | bash && sdk install gradle
```

**macOS** (Homebrew)

```sh
brew install openjdk@21 maven gradle
sudo ln -sfn "$(brew --prefix openjdk@21)/libexec/openjdk.jdk" /Library/Java/JavaVirtualMachines/openjdk-21.jdk
```

Docker is installed as described in the [Docker guide](../docker/README.md).

### Check your setup

```sh
java -version && javac -version     # 21.x
mvn -version && gradle --version
```

## Planned exercises

| # | Exercise | Topics |
|---|----------|--------|
| 01 | The JDK | `javac`, `java`, `jar`, the classpath, modules, `jshell` |
| 02 | Maven | the POM, lifecycle, dependencies and scopes, plugins, the wrapper |
| 03 | Gradle | Kotlin DSL, tasks, dependency configurations, the wrapper |
| 04 | Object-oriented programming | classes, interfaces, inheritance, `equals`/`hashCode` |
| 05 | Generics and collections | `List`/`Map`/`Set`, wildcards, immutability |
| 06 | Exceptions | checked vs unchecked, try-with-resources, custom exceptions |
| 07 | Modern Java | records, sealed types, pattern matching, `switch` expressions |
| 08 | Lambdas and streams | functional interfaces, method references, collectors |
| 09 | I/O and NIO | `java.nio.file`, buffers, charsets |
| 10 | Concurrency | executors, `CompletableFuture`, locks, virtual threads |
| 11 | Testing with JUnit 5 and Mockito | assertions, parameterized tests, mocks, coverage with JaCoCo |
| 12 | Debugging | jdb, remote debugging over JDWP, thread dumps, Java Flight Recorder |
| 13 | Sockets | `ServerSocket`, `Socket`, a server with virtual threads |
| 14 | NIO selector server | non-blocking channels, `Selector` |
| 15 | HTTP | `HttpClient`, the built-in `HttpServer` |
| 16 | Cryptography with the JCA | `MessageDigest`, `Mac`, AES-GCM, PBKDF2, Ed25519 |
| 17 | TLS | `SSLSocket`, `SSLContext`, keystores with `keytool` |
| 18 | Spring Boot | starters, auto-configuration, profiles, Actuator |
| 19 | REST APIs with Spring | controllers, validation, error handling, OpenAPI |
| 20 | Spring Data JPA | entities, repositories, transactions, PostgreSQL |
| 21 | Spring Security | authentication, password hashing, JWT, method security |
| 22 | Testing Spring applications | `@SpringBootTest`, MockMvc, Testcontainers |
| 23 | Capstone | a secure REST service with Spring Boot, PostgreSQL and TLS |

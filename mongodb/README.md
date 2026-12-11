# MongoDB

> **Status: planned.** This README lists the dependencies and the planned exercises. The exercises will follow the same layout as the [C guide](../c/README.md), with `mongosh` scripts (and driver code where noted) in each `solution/`.

A guide to MongoDB: documents and BSON, CRUD and queries, indexes, the aggregation pipeline, schema design, validation, transactions, replication, security (authentication, TLS, encryption), and using MongoDB from application code.

## Dependencies

| Tool | Used for |
|------|----------|
| MongoDB Community Server ≥ 7 | the database |
| `mongosh` | the MongoDB shell |
| MongoDB Database Tools | `mongodump`, `mongorestore`, `mongoimport` |
| MongoDB Compass (optional) | a graphical client |
| Docker | the easiest way to run the server and replica sets |
| Python 3 or a JDK | the driver exercise (see the [Python](../python/README.md) and [Java](../java/README.md) guides) |

### Dev container (recommended)

This unit's [dev container](.devcontainer/devcontainer.json) has every tool above preinstalled, so your machine only needs Docker and VS Code (see [Dev containers](../README.md#dev-containers) in the root README):

1. Open `mongodb/mongodb.code-workspace` in VS Code (**File → Open Workspace from File**).
2. Run **Dev Containers: Reopen in Container** from the command palette. The first build takes a few minutes; later starts are quick.

Notes:

- MongoDB 8 runs in a second container, `db`. In the terminal, connect with `mongosh "$MONGODB_URI"` (that is, `mongodb://db:27017`). From your machine, for example from Compass, use `mongodb://localhost:27017`.
- The workspace container is built from the same `mongo:8` image, so `mongosh`, `mongodump`, `mongorestore` and `mongoimport` match the server. It also has Python 3 and Java 21 with Maven for the driver exercise.
- The data lives in a Docker volume, so it survives rebuilds. To start from scratch, stop the dev container and delete the volume whose name ends in `_mongodata` (`docker volume ls`).

To install the tools on your own machine instead, follow the steps below.

### Install

MongoDB is not in the Debian or Fedora repositories. The simplest setup is the server in Docker and the client tools on the host.

**Server, with Docker** (any platform; see the [Docker guide](../docker/README.md))

```sh
docker run -d --name mongo -p 27017:27017 mongo:8
```

**Debian / Ubuntu / WSL2** (tools from MongoDB's repository)

Follow <https://www.mongodb.com/docs/manual/administration/install-on-linux/> to add the repository, then:

```sh
sudo apt install mongodb-mongosh mongodb-database-tools
```

**Fedora**

Add MongoDB's yum repository (same page as above), then:

```sh
sudo dnf install mongodb-mongosh mongodb-database-tools
```

**macOS** (Homebrew)

```sh
brew tap mongodb/brew
brew install mongodb-community mongosh mongodb-database-tools
brew services start mongodb-community
```

### Check your setup

```sh
mongosh --version
mongosh --eval 'db.runCommand({ ping: 1 })'
```

## Planned exercises

| # | Exercise | Topics |
|---|----------|--------|
| 01 | Setup and mongosh | running the server, connecting, databases and collections |
| 02 | Documents and BSON | types, `_id` and ObjectId, embedded documents and arrays |
| 03 | CRUD | `insertOne/Many`, `find`, `updateOne/Many`, `deleteOne/Many` |
| 04 | Query operators | comparison, logical, array and element operators |
| 05 | Projections, sorting and pagination | projections, `sort`, `skip`/`limit`, range pagination |
| 06 | Indexes | single-field, compound, multikey, text and TTL indexes |
| 07 | The aggregation pipeline | `$match`, `$group`, `$project`, `$lookup`, `$unwind` |
| 08 | Schema design | embedding vs referencing, common patterns, anti-patterns |
| 09 | Schema validation | `$jsonSchema`, validation levels and actions |
| 10 | Transactions | multi-document transactions, read and write concerns |
| 11 | Replica sets | a three-node replica set in Docker, failover, read preference |
| 12 | Authentication and roles | users, built-in and custom roles |
| 13 | Encryption | TLS connections, encryption at rest, client-side field-level encryption |
| 14 | Debugging and performance | `explain()`, the profiler, `currentOp`, logs |
| 15 | Backups and data import | `mongodump`, `mongorestore`, `mongoimport` |
| 16 | Using a driver | the Python (PyMongo) and Java drivers, connection pooling |
| 17 | Capstone | the data layer of an application: model, indexes, aggregations |

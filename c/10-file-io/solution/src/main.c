#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "bytes.h"
#include "crc32.h"
#include "fdio.h"

#define MAGIC "CARC"
#define VERSION 1
#define HEADER_SIZE 10     /* magic(4) + version(2) + count(4) */
#define ENTRY_FIXED 12     /* size(8) + crc(4), after name_len(2) + name */
#define MAX_NAME 255
#define CHUNK 65536

static const char *base_name(const char *path) {
    const char *slash = strrchr(path, '/');
    return slash != NULL ? slash + 1 : path;
}

static bool safe_name(const char *name) {
    return name[0] != '\0' && strchr(name, '/') == NULL && strcmp(name, ".") != 0 &&
           strcmp(name, "..") != 0;
}

/* --- pack ------------------------------------------------------------------- */

/* Appends one file to the archive: name, size, a CRC placeholder, the data,
 * and finally seeks back to fill in the CRC. */
static int pack_one(FILE *out, const char *path) {
    const char *name = base_name(path);
    size_t name_len = strlen(name);
    if (!safe_name(name) || name_len > MAX_NAME) {
        fprintf(stderr, "carc: bad file name '%s'\n", path);
        return -1;
    }

    int fd = open(path, O_RDONLY);
    if (fd < 0) {
        perror(path);
        return -1;
    }
    struct stat st;
    if (fstat(fd, &st) != 0 || !S_ISREG(st.st_mode)) {
        fprintf(stderr, "carc: '%s' is not a regular file\n", path);
        close(fd);
        return -1;
    }

    uint8_t hdr[2];
    put_u16le(hdr, (uint16_t)name_len);
    uint8_t fixed[ENTRY_FIXED];
    put_u64le(fixed, (uint64_t)st.st_size);
    put_u32le(fixed + 8, 0); /* CRC placeholder */

    int rc = -1;
    if (fwrite(hdr, 1, sizeof hdr, out) != sizeof hdr || fwrite(name, 1, name_len, out) != name_len) {
        perror("carc: write");
        goto done;
    }
    off_t crc_pos = ftello(out); /* remember where the CRC goes: after the size */
    if (crc_pos < 0 || fwrite(fixed, 1, sizeof fixed, out) != sizeof fixed) {
        perror("carc: write");
        goto done;
    }
    crc_pos += 8;

    static uint8_t buf[CHUNK];
    uint32_t crc = 0;
    uint64_t total = 0;
    ssize_t n;
    while ((n = read_retry(fd, buf, sizeof buf)) > 0) {
        if (fwrite(buf, 1, (size_t)n, out) != (size_t)n) {
            perror("carc: write");
            goto done;
        }
        crc = crc32_update(crc, buf, (size_t)n);
        total += (uint64_t)n;
    }
    if (n < 0) {
        perror(path);
        goto done;
    }
    if (total != (uint64_t)st.st_size) {
        fprintf(stderr, "carc: '%s' changed while reading\n", path);
        goto done;
    }

    uint8_t crcbuf[4];
    put_u32le(crcbuf, crc);
    if (fseeko(out, crc_pos, SEEK_SET) != 0 || fwrite(crcbuf, 1, 4, out) != 4 ||
        fseeko(out, 0, SEEK_END) != 0) {
        perror("carc: write");
        goto done;
    }
    rc = 0;

done:
    close(fd);
    return rc;
}

static int cmd_pack(const char *archive, int nfiles, char **files) {
    char tmp[4096];
    int len = snprintf(tmp, sizeof tmp, "%s.tmp", archive);
    if (len < 0 || (size_t)len >= sizeof tmp) {
        fprintf(stderr, "carc: archive name too long\n");
        return 1;
    }

    FILE *out = fopen(tmp, "wb");
    if (out == NULL) {
        perror(tmp);
        return 1;
    }

    uint8_t hdr[HEADER_SIZE];
    memcpy(hdr, MAGIC, 4);
    put_u16le(hdr + 4, VERSION);
    put_u32le(hdr + 6, (uint32_t)nfiles);

    bool ok = fwrite(hdr, 1, sizeof hdr, out) == sizeof hdr;
    for (int i = 0; ok && i < nfiles; i++) {
        ok = pack_one(out, files[i]) == 0;
    }

    /* Make the data durable before the rename makes it visible. */
    ok = ok && fflush(out) == 0 && fsync(fileno(out)) == 0;
    if (fclose(out) != 0) {
        ok = false;
    }
    if (!ok || rename(tmp, archive) != 0) {
        if (ok) {
            perror("carc: rename");
        }
        unlink(tmp);
        return 1;
    }
    return 0;
}

/* --- reading ------------------------------------------------------------------ */

struct reader {
    FILE *in;
    const char *path;
    uint64_t file_size;
};

static int read_exact(struct reader *r, void *buf, size_t len) {
    if (fread(buf, 1, len, r->in) != len) {
        fprintf(stderr, "carc: %s: %s\n", r->path,
                ferror(r->in) ? strerror(errno) : "unexpected end of file");
        return -1;
    }
    return 0;
}

static int open_archive(struct reader *r, const char *path, uint32_t *count) {
    r->path = path;
    r->in = fopen(path, "rb");
    if (r->in == NULL) {
        perror(path);
        return -1;
    }
    struct stat st;
    if (fstat(fileno(r->in), &st) != 0) {
        perror(path);
        fclose(r->in);
        return -1;
    }
    r->file_size = (uint64_t)st.st_size;

    uint8_t hdr[HEADER_SIZE];
    if (read_exact(r, hdr, sizeof hdr) != 0) {
        fclose(r->in);
        return -1;
    }
    if (memcmp(hdr, MAGIC, 4) != 0) {
        fprintf(stderr, "carc: %s: not a carc archive\n", path);
        fclose(r->in);
        return -1;
    }
    if (get_u16le(hdr + 4) != VERSION) {
        fprintf(stderr, "carc: %s: unsupported version %u\n", path, get_u16le(hdr + 4));
        fclose(r->in);
        return -1;
    }
    *count = get_u32le(hdr + 6);
    return 0;
}

struct entry {
    char name[MAX_NAME + 1];
    uint64_t size;
    uint32_t crc;
};

/* Reads an entry header and validates it against the real file size. */
static int read_entry(struct reader *r, struct entry *e) {
    uint8_t b[ENTRY_FIXED];
    if (read_exact(r, b, 2) != 0) {
        return -1;
    }
    size_t name_len = get_u16le(b);
    if (name_len == 0 || name_len > MAX_NAME) {
        fprintf(stderr, "carc: %s: invalid name length %zu\n", r->path, name_len);
        return -1;
    }
    if (read_exact(r, e->name, name_len) != 0) {
        return -1;
    }
    e->name[name_len] = '\0';
    if (memchr(e->name, '\0', name_len) != NULL) {
        fprintf(stderr, "carc: %s: name contains a NUL byte\n", r->path);
        return -1;
    }
    if (read_exact(r, b, ENTRY_FIXED) != 0) {
        return -1;
    }
    e->size = get_u64le(b);
    e->crc = get_u32le(b + 8);

    off_t pos = ftello(r->in);
    if (pos < 0 || e->size > r->file_size - (uint64_t)pos) {
        fprintf(stderr, "carc: %s: entry '%s' claims %" PRIu64 " bytes, archive is too short\n",
                r->path, e->name, e->size);
        return -1;
    }
    return 0;
}

static int cmd_list(const char *archive) {
    struct reader r;
    uint32_t count;
    if (open_archive(&r, archive, &count) != 0) {
        return 1;
    }
    int status = 0;
    for (uint32_t i = 0; i < count; i++) {
        struct entry e;
        if (read_entry(&r, &e) != 0 || fseeko(r.in, (off_t)e.size, SEEK_CUR) != 0) {
            status = 1;
            break;
        }
        printf("%8" PRIu64 "  %08" PRIx32 "  %s\n", e.size, e.crc, e.name);
    }
    fclose(r.in);
    return status;
}

static int extract_one(struct reader *r, const struct entry *e, const char *dir) {
    char path[4096];
    int len = snprintf(path, sizeof path, "%s/%s", dir, e->name);
    if (len < 0 || (size_t)len >= sizeof path) {
        fprintf(stderr, "carc: path too long\n");
        return -1;
    }
    int fd = open(path, O_WRONLY | O_CREAT | O_EXCL, 0644);
    if (fd < 0) {
        perror(path);
        return -1;
    }

    static uint8_t buf[CHUNK];
    uint64_t left = e->size;
    uint32_t crc = 0;
    int rc = 0;
    while (left > 0 && rc == 0) {
        size_t n = left < sizeof buf ? (size_t)left : sizeof buf;
        if (read_exact(r, buf, n) != 0) {
            rc = -1;
        } else if (write_all(fd, buf, n) != 0) {
            perror(path);
            rc = -1;
        } else {
            crc = crc32_update(crc, buf, n);
            left -= n;
        }
    }
    if (close(fd) != 0 && rc == 0) {
        perror(path);
        rc = -1;
    }
    if (rc == 0 && crc != e->crc) {
        fprintf(stderr, "carc: %s: CRC mismatch (expected %08" PRIx32 ", got %08" PRIx32 ")\n",
                e->name, e->crc, crc);
        rc = -1;
    }
    if (rc != 0) {
        unlink(path); /* do not leave partial or corrupt files behind */
    }
    return rc;
}

static int cmd_extract(const char *archive, const char *dir) {
    struct reader r;
    uint32_t count;
    if (open_archive(&r, archive, &count) != 0) {
        return 1;
    }
    int status = 0;
    for (uint32_t i = 0; i < count && status == 0; i++) {
        struct entry e;
        if (read_entry(&r, &e) != 0) {
            status = 1;
        } else if (!safe_name(e.name)) {
            fprintf(stderr, "carc: refusing unsafe name '%s'\n", e.name);
            status = 1;
        } else if (extract_one(&r, &e, dir) != 0) {
            status = 1;
        }
    }
    fclose(r.in);
    return status;
}

int main(int argc, char *argv[]) {
    if (argc >= 4 && strcmp(argv[1], "pack") == 0) {
        return cmd_pack(argv[2], argc - 3, argv + 3);
    }
    if (argc == 3 && strcmp(argv[1], "list") == 0) {
        return cmd_list(argv[2]);
    }
    if (argc == 4 && strcmp(argv[1], "extract") == 0) {
        return cmd_extract(argv[2], argv[3]);
    }
    fprintf(stderr, "usage: carc pack <archive> <file>...\n"
                    "       carc list <archive>\n"
                    "       carc extract <archive> <dir>\n");
    return 1;
}

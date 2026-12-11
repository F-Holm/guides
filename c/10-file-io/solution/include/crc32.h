#ifndef CRC32_H
#define CRC32_H

#include <stddef.h>
#include <stdint.h>

/* CRC-32 (IEEE 802.3, as in zlib/gzip/PNG). Start with crc = 0 and feed the
 * data in as many chunks as you like: crc = crc32_update(crc, buf, n). */
uint32_t crc32_update(uint32_t crc, const void *data, size_t len);

#endif /* CRC32_H */

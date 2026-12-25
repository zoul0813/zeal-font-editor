#include "save.h"
#include <string.h>
#include <zos_errors.h>
#include <zos_vfs.h>

static uint8_t disk_buffer[256];
typedef struct {
    const char *path;
    char backup[PATH_MAX];
    uint32_t size;
    uint8_t exists;
} Destination;

static uint8_t exact_io(zos_dev_t fd, uint16_t bytes, uint8_t writing) {
    uint8_t *p = disk_buffer;
    while (bytes) {
        uint16_t boundary = DOC_PAGE_BYTES - ((uint16_t)(uintptr_t)p & (DOC_PAGE_BYTES - 1));
        uint16_t n = bytes < boundary ? bytes : boundary;
        uint16_t asked = n;
        if ((writing ? write(fd, p, &n) : read(fd, p, &n)) || !n || n > asked) return 0;
        bytes -= n;
        p += n;
    }
    return 1;
}

static const char *preflight(Destination *d, const char *path, const char *suffix,
                             uint8_t overwrite) {
    zos_stat_t st;
    uint8_t status;
    uint16_t n = strlen(path);
    if (n < 5 || n >= PATH_MAX || path[n - 4] != '.' || path[0] == '#') return "INVALID SAVE PATH";
    for (uint8_t i = 0; i < 3; ++i) {
        char c = path[n - 3 + i];
        if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
        if (c != suffix[i]) return "CHECK SAVE FILE EXTENSION";
    }
    d->path = path;
    memcpy(d->backup, path, n + 1);
    d->backup[n - 3] = 'b';
    status = stat(path, &st);
    d->exists = !status;
    if (d->exists) {
        if (!overwrite) return "OVERWRITE CONFIRMATION REQUIRED";
        d->size = st.s_size;
        if (d->size > 65536UL) return "EXISTING FILE TOO LARGE TO BACK UP";
    } else if (status != ERR_NO_SUCH_ENTRY) return "CANNOT CHECK DESTINATION";
    if (stat(d->backup, &st) != ERR_NO_SUCH_ENTRY) return "MOVE EXISTING .B12/.BTS/.BTP FIRST";
    return 0;
}

/* Collect recovery copies before opening either original for truncation.
 * Zeal OS exposes no atomic pair replace, exclusive create or VFS space
 * query here. While in this single-user utility, do not modify the media
 * from another writer. A write failure deliberately leaves recovery files. */
static uint8_t copy_original(const Destination *d) {
    zos_dev_t in, out;
    uint32_t remaining;
    uint8_t closed;
    if (!d->exists) return 1;
    remaining = d->size;
    in = open(d->path, O_RDONLY);
    if (in < 0) return 0;
    out = open(d->backup, O_WRONLY | O_CREAT);
    if (out < 0) { close(in); return 0; }
    while (remaining) {
        uint16_t n = remaining > sizeof(disk_buffer) ? sizeof(disk_buffer) : remaining;
        if (!exact_io(in, n, 0) || !exact_io(out, n, 1)) break;
        remaining -= n;
    }
    closed = !close(in);
    if (close(out) || !closed || remaining) {
        rm(d->backup);
        return 0;
    }
    return 1;
}

static uint8_t write_glyphs(zos_dev_t f, const FontDoc *doc) {
    uint16_t stride = doc_stride(doc);
    uint16_t slots_per_chunk = sizeof(disk_buffer) / stride;
    for (uint16_t i = 0; i < doc->slots;) {
        uint16_t n = doc->slots - i, bytes = 0;
        if (n > slots_per_chunk) n = slots_per_chunk;
        while (n--) {
            doc_read(doc, i++, disk_buffer + bytes);
            bytes += stride;
        }
        if (!exact_io(f, bytes, 1)) return 0;
    }
    return 1;
}

static uint8_t write_palette(zos_dev_t f, const FontDoc *doc) {
    for (uint16_t at = 0; at < doc->palette_size;) {
        uint16_t n = doc->palette_size - at;
        if (n > sizeof(disk_buffer) / 2) n = sizeof(disk_buffer) / 2;
        for (uint16_t i = 0; i < n; ++i) {
            uint16_t v = doc->rgb[at++];
            disk_buffer[2 * i] = v & 255;
            disk_buffer[2 * i + 1] = v >> 8;
        }
        if (!exact_io(f, n * 2, 1)) return 0;
    }
    return 1;
}

const char *font_save(const FontDoc *doc, const char *main_path, const char *palette_path,
                      uint8_t overwrite, uint8_t *complete) {
    Destination main, palette;
    const char *err;
    zos_dev_t fd;
    uint8_t ok;
    *complete = 0;
    if (!doc->used || !doc->slots || !main_path) return "NO DOCUMENT OR FILE PATH";
    if (doc->depth && (!palette_path || !doc->palette_size || doc->palette_size > ZTP_ENTRIES))
        return "NO GAME PALETTE OR PATH";
    err = preflight(&main, main_path, doc->depth ? "zts" : "f12", overwrite);
    if (err) return err;
    if (doc->depth) {
        err = preflight(&palette, palette_path, "ztp", overwrite);
        if (err) return err;
    }
    if (!copy_original(&main)) return "CHECK WRITABILITY OR SPACE FOR RECOVERY COPY";
    if (doc->depth && !copy_original(&palette)) {
        if (main.exists) rm(main.backup);
        return "CHECK WRITABILITY OR SPACE FOR .BTP COPY";
    }
    fd = open(main.path, O_WRONLY | O_CREAT | O_TRUNC);
    if (fd < 0) return "FONT OPEN FAILED - CHECK ORIGINAL OR RECOVERY";
    ok = write_glyphs(fd, doc);
    if (close(fd) || !ok) return "FONT WRITE FAILED - CHECK .B12/.BTS RECOVERY";
    if (doc->depth) {
        fd = open(palette.path, O_WRONLY | O_CREAT | O_TRUNC);
        if (fd < 0) return "ZTS WRITTEN - ZTP OPEN FAILED - CHECK RECOVERY";
        ok = write_palette(fd, doc);
        if (close(fd) || !ok) return "ZTS WRITTEN - ZTP WRITE FAILED - CHECK RECOVERY";
    }
    *complete = 1;
    ok = !main.exists || !rm(main.backup);
    if (doc->depth && palette.exists && rm(palette.backup)) ok = 0;
    return ok ? 0 : "SAVED - RECOVERY COPY STILL PRESENT";
}

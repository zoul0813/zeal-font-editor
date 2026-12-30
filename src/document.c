#include "document.h"
#include "window.h"
#include <string.h>
#include <zos_sys.h>
#include <zos_vfs.h>
#include <zos_errors.h>
#include "arcade16.inc"

static uint8_t io_buffer[256];
/* Two descriptors (active and staged), not two copies of unbanked art. */
static FontDoc staged;

static uint8_t read_exact(zos_dev_t fd, uint8_t *p, uint16_t length) {
    while (length) {
        uint16_t boundary = DOC_PAGE_BYTES - ((uint16_t)(uintptr_t)p & (DOC_PAGE_BYTES - 1));
        uint16_t n = length < boundary ? length : boundary;
        uint16_t asked = n;
        if (read(fd, p, &n) || !n || n > asked) return 0;
        p += n;
        length -= n;
    }
    return 1;
}

void doc_drop(FontDoc *doc) {
    while (doc->used) pfree(doc->pages[--doc->used]);
    doc->slots = 0;
}

static uint8_t grow(FontDoc *doc, uint8_t total) {
    while (doc->used < total) {
        if (palloc(&doc->pages[doc->used])) return 0;
        ++doc->used;
    }
    return 1;
}

static void replace(FontDoc *active) {
    doc_drop(active);
    *active = staged;
    staged.used = 0;
}

uint16_t doc_stride(const FontDoc *doc) {
    return doc->depth ? zts_stride(doc->depth) : F12_ROWS;
}

static void raw_slot(const FontDoc *doc, uint16_t slot, void *raw, uint8_t write) {
    uint16_t length = doc_stride(doc);
    uint16_t offset = slot * length;
    if (slot >= doc->slots) return;
    window_copy(doc->pages[offset >> 14], offset & (DOC_PAGE_BYTES - 1), raw, length, write);
}

void doc_read(const FontDoc *doc, uint16_t slot, uint8_t *raw) {
    raw_slot(doc, slot, raw, 0);
}

void doc_write(const FontDoc *doc, uint16_t slot, const uint8_t *raw) {
    raw_slot(doc, slot, (void *)raw, 1);
}

void doc_patch(const FontDoc *doc, uint16_t slot, uint8_t index, uint8_t value) {
    uint16_t length = doc_stride(doc), offset;
    if (slot >= doc->slots || index >= length) return;
    offset = slot * length + index;
    window_copy(doc->pages[offset >> 14], offset & (DOC_PAGE_BYTES - 1), &value, 1, 1);
}

static const char *failed(zos_dev_t fd, const char *message) {
    if (fd >= 0) close(fd);
    doc_drop(&staged);
    return message;
}

static const char *load_text(FontDoc *active, const uint8_t *vram_copy, const char *path,
                             uint8_t font_page, uint16_t font_offset) {
    zos_stat_t st;
    zos_dev_t fd = -1;
    uint16_t remaining = 0;
    if (path) {
        fd = open(path, O_RDONLY);
        if (fd < 0) return "CANNOT OPEN F12";
        if (dstat(fd, &st) || !f12_size_valid(st.s_size))
            return failed(fd, "F12 NEEDS 12 TO 3072 WHOLE-GLYPH BYTES");
        remaining = st.s_size;
    }
    if (!grow(&staged, 1)) return failed(fd, "NOT ENOUGH RAM FOR FONT");
    staged.depth = 0;
    staged.slots = F12_GLYPHS;
    staged.palette_size = 0;
    memset(staged.rgb, 0, sizeof(staged.rgb));
    staged.rgb[0] = 0x0022;
    staged.rgb[1] = 0xffdf;
    for (uint16_t off = 0; off < F12_BYTES; off += sizeof(io_buffer)) {
        uint16_t n = remaining > sizeof(io_buffer) ? sizeof(io_buffer) : remaining;
        if (vram_copy) memcpy(io_buffer, vram_copy + off, sizeof(io_buffer));
        else window_copy(font_page, font_offset + off, io_buffer, sizeof(io_buffer), 0);
        if (n && !read_exact(fd, io_buffer, n)) return failed(fd, "F12 READ FAILED");
        window_copy(staged.pages[0], off, io_buffer, sizeof(io_buffer), 1);
        remaining -= n;
    }
    if (fd >= 0 && close(fd)) return failed(-1, "F12 CLOSE FAILED");
    replace(active);
    return 0;
}

const char *doc_text(FontDoc *active, const uint8_t *vram_copy, const char *path) {
    return load_text(active, vram_copy, path, 0, 0);
}

const char *doc_text_from_vram(FontDoc *active, const char *path, uint8_t page, uint16_t offset) {
    return load_text(active, 0, path, page, offset);
}

static void default_palette(uint8_t depth) {
    static const uint16_t base[16] = {
        0x0000, 0xffdf, 0x10c5, 0x426a, 0xaa89, 0xea67, 0xf4e9, 0xfe4d,
        0x8f0b, 0x3dab, 0x4ebf, 0x3a7b, 0x9bff, 0xf5db, 0xf2af, 0xae57
    };
    staged.palette_size = 1u << depth;
    memcpy(staged.rgb, base, sizeof(base));
    for (uint16_t i = 16; i < ZTP_ENTRIES; ++i)
        staged.rgb[i] = ((i & 224) << 8) | ((i & 28) << 6) | ((i & 3) * 10);
}

static const char *game_palette(const char *ztp) {
    zos_dev_t fd = open(ztp, O_RDONLY);
    zos_stat_t st;
    uint16_t entries;
    if (fd == -ERR_NO_SUCH_ENTRY) {
        /* A missing same-stem default is handled by passing NULL instead;
         * an explicitly named alternate must never silently fall back. */
        return "ZTP NOT FOUND";
    }
    if (fd < 0) return "CANNOT OPEN ZTP";
    if (dstat(fd, &st) || !(entries = ztp_entries(st.s_size))) {
        close(fd);
        return "ZTP NEEDS 2 TO 512 RGB565 BYTES";
    }
    for (uint16_t at = 0; at < entries;) {
        uint16_t n = entries - at;
        if (n > sizeof(io_buffer) / 2) n = sizeof(io_buffer) / 2;
        if (!read_exact(fd, io_buffer, n * 2)) {
            close(fd);
            return "ZTP READ FAILED";
        }
        for (uint16_t i = 0; i < n; ++i)
            staged.rgb[at++] = io_buffer[2 * i] | ((uint16_t)io_buffer[2 * i + 1] << 8);
    }
    if (close(fd)) return "ZTP CLOSE FAILED";
    staged.palette_size = entries;
    return 0;
}

static void starter_slot(uint16_t slot, uint8_t depth) {
    uint16_t len = zts_stride(depth);
    memset(io_buffer, 0, len);
    if (slot < 32 || slot > 126) return;
    if (depth == 1) {
        memcpy(io_buffer, arcade_1bpp[slot - 32], 32);
        return;
    }
    const uint8_t *src = arcade_1bpp[slot - 32];
    uint16_t offset = 0;
    uint8_t group = 8 / depth, remaining = group, out = 0;
    for (uint8_t i = 0; i < 32; ++i) {
        for (uint8_t bit = 128; bit; bit >>= 1) {
            out = (out << depth) | !!(src[i] & bit);
            if (!--remaining) {
                io_buffer[offset++] = out;
                remaining = group;
                out = 0;
            }
        }
    }
}

const char *doc_game(FontDoc *active, uint8_t depth, const char *zts, const char *ztp) {
    zos_dev_t fd = -1;
    zos_stat_t st;
    const char *error;
    uint16_t stride = zts_stride(depth), count = 256;
    if (!stride) return "CHOOSE 1/2/4/8BPP";
    if (zts) {
        fd = open(zts, O_RDONLY);
        if (fd < 0) return "CANNOT OPEN ZTS";
        if (dstat(fd, &st) || !(count = zts_slots(depth, st.s_size)))
            return failed(fd, "CHECK RAW ZTS SIZE AND DEPTH");
    }
    if (!grow(&staged, zts_pages(depth, count))) return failed(fd, "NOT ENOUGH RAM FOR CANDIDATE");
    staged.depth = depth;
    staged.slots = count;
    memset(io_buffer, 0, sizeof(io_buffer));
    for (uint16_t i = 0; i < count; ++i) {
        if (fd < 0) starter_slot(i, depth);
        else if (!read_exact(fd, io_buffer, stride)) return failed(fd, "ZTS READ FAILED");
        doc_write(&staged, i, io_buffer);
    }
    if (fd >= 0 && close(fd)) return failed(-1, "ZTS CLOSE FAILED");
    default_palette(depth);
    if (ztp && (error = game_palette(ztp))) return failed(-1, error);
    replace(active);
    return 0;
}

const char *doc_append(FontDoc *doc) {
    if (!doc->depth) return "F12 HAS EXACTLY 256 GLYPHS";
    if (doc->slots >= zts_limit(doc->depth)) return "ZTS SLOT LIMIT REACHED";
    if (!grow(doc, zts_pages(doc->depth, doc->slots + 1))) return "NOT ENOUGH RAM FOR NEW SLOT";
    memset(io_buffer, 0, sizeof(io_buffer));
    ++doc->slots;
    doc_write(doc, doc->slots - 1, io_buffer);
    return 0;
}

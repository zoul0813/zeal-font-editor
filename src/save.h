#ifndef ZFONT_SAVE_H
#define ZFONT_SAVE_H
#include "document.h"
/* Return NULL on success. A non-NULL notice may still describe a complete
 * save (with backups left behind); the caller must consult complete. */
const char *font_save(const FontDoc *doc, const char *main_path, const char *palette_path,
                      uint8_t overwrite, uint8_t *complete);
#endif

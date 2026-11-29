#ifndef FONTS_H_
#define FONTS_H_
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

/* Column-major glyphs, one byte per column, bit 0 is the top pixel.
 * Each glyph occupies width bytes; index = ASCII code - first.
 * Optional widths has one cell width per glyph in 1..width; data's stride
 * stays fixed. height = 1..8, width = 1..255, spacing is in pixels.
 * Caller supplies (last-first+1)*width data bytes and, if used, last-first+1
 * width bytes. Const arrays can live in flash.
 * Custom fixed 3x5 font containing only 'A':
 *   static const uint8_t a[] = {0x1e, 0x05, 0x1e};
 *   static const MAX7219_Font font = {a, 0, 'A', 'A', 3, 5, 1};
 */
typedef struct MAX7219_Font {
    const uint8_t *data;
    const uint8_t *widths;
    uint8_t first, last;
    uint8_t width, height, spacing;
} MAX7219_Font;

/* Printable ASCII 32..126. 3x5 uses uppercase forms for lowercase letters.
 * 5x7 has distinct lowercase glyphs. Disable unused fonts project-wide. */
#ifndef MAX7219_ENABLE_FONT_3X5
#define MAX7219_ENABLE_FONT_3X5 1
#endif
#ifndef MAX7219_ENABLE_FONT_5X7
#define MAX7219_ENABLE_FONT_5X7 1
#endif
#if MAX7219_ENABLE_FONT_3X5
extern const uint8_t font_3x5[95 * 3];
extern const MAX7219_Font MAX7219_Font3x5;
#endif
#if MAX7219_ENABLE_FONT_5X7
extern const uint8_t font_5x7[95 * 5];
extern const MAX7219_Font MAX7219_Font5x7;
#endif
#ifdef __cplusplus
}
#endif
#endif /* FONTS_H_ */

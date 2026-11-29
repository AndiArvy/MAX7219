#include "MAX7219.h"
#include <limits.h>
#include <stddef.h>
#include <string.h>

enum {
    REG_NOOP = 0x00, REG_DIGIT0 = 0x01, REG_DECODE = 0x09,
    REG_INTENSITY = 0x0a, REG_SCAN_LIMIT = 0x0b,
    REG_SHUTDOWN = 0x0c, REG_TEST = 0x0f
};

/* Alignment matters: HAL reads uint16_t values for 16-bit SPI. */
typedef union {
    uint16_t words[MAX7219_MAX_MODULES];
    uint8_t bytes[MAX7219_MAX_MODULES * 2];
} Packet;

static bool ready(const MAX7219_HandleTypeDef *dev)
{
    return dev != NULL && dev->_initialized;
}

static void packet_set(const MAX7219_HandleTypeDef *dev, Packet *packet,
                       uint8_t module, uint8_t address, uint8_t value)
{
    uint8_t slot = dev->_config.reverse_chain ? module :
        (uint8_t)(dev->_config.module_count - 1U - module);
    if (dev->_config.spi->Init.DataSize == SPI_DATASIZE_16BIT) {
        packet->words[slot] = (uint16_t)(((uint16_t)address << 8) | value);
    } else {
        packet->bytes[2U * slot] = address;
        packet->bytes[2U * slot + 1U] = value;
    }
}

static HAL_StatusTypeDef transmit(MAX7219_HandleTypeDef *dev, Packet *packet)
{
    uint16_t count = dev->_config.module_count;
    HAL_StatusTypeDef status;
    if (dev->_config.spi->Init.DataSize == SPI_DATASIZE_8BIT) {
        count = (uint16_t)(count * 2U);
    }
    HAL_GPIO_WritePin(dev->_config.cs_port, dev->_config.cs_pin, GPIO_PIN_RESET);
    status = HAL_SPI_Transmit(dev->_config.spi, packet->bytes, count, dev->_config.timeout_ms);
    HAL_GPIO_WritePin(dev->_config.cs_port, dev->_config.cs_pin, GPIO_PIN_SET);
    if (status != HAL_OK) {
        dev->_invalid_rows = 0xffU;
        /* CS rising after a partial shift may latch an unintended control
         * register. Resending pixels alone cannot recover that condition.
         * HAL_BUSY sends nothing; other failures require bus recovery + Init. */
        if (status != HAL_BUSY) { dev->_initialized = false; }
    }
    return status;
}

/* target < 0 broadcasts; all other logical modules receive NO-OP. */
static HAL_StatusTypeDef control(MAX7219_HandleTypeDef *dev, uint8_t address,
                                 uint8_t value, int target)
{
    Packet packet;
    uint8_t module;
    if (!ready(dev)) { return HAL_ERROR; }
    for (module = 0; module < dev->_config.module_count; ++module) {
        bool selected = target < 0 || target == module;
        packet_set(dev, &packet, module, selected ? address : REG_NOOP,
                   selected ? value : 0U);
    }
    return transmit(dev, &packet);
}

HAL_StatusTypeDef MAX7219_Init(MAX7219_HandleTypeDef *dev, const MAX7219_Config *config)
{
    MAX7219_Config copy;
    HAL_StatusTypeDef status;
    static const uint8_t setup[][2] = {
        {REG_SHUTDOWN, 0}, {REG_TEST, 0}, {REG_DECODE, 0}, {REG_SCAN_LIMIT, 7}
    };
    size_t i;
    if (dev == NULL) { return HAL_ERROR; }
    if (config == NULL) { dev->_initialized = false; return HAL_ERROR; }
    copy = *config;
    dev->_initialized = false;
    if (copy.spi == NULL || copy.cs_port == NULL || copy.cs_pin == 0U ||
        (copy.cs_pin & (uint16_t)(copy.cs_pin - 1U)) != 0U ||
        copy.module_count == 0U || copy.module_count > MAX7219_MAX_MODULES ||
        (copy.orientation & ~MAX7219_ORIENTATION_MASK) != 0U || copy.brightness > 15U ||
        copy.spi->Init.FirstBit != SPI_FIRSTBIT_MSB ||
        (copy.spi->Init.DataSize != SPI_DATASIZE_8BIT &&
         copy.spi->Init.DataSize != SPI_DATASIZE_16BIT)) {
        return HAL_ERROR;
    }
    if (copy.timeout_ms == 0U) { copy.timeout_ms = 10U; }
    memset(dev, 0, sizeof(*dev));
    dev->_config = copy;
    memset(dev->_orientation, copy.orientation, copy.module_count);
    dev->_invalid_rows = 0xffU;
    dev->_initialized = true;
    HAL_GPIO_WritePin(copy.cs_port, copy.cs_pin, GPIO_PIN_SET);
    for (i = 0; i < sizeof(setup) / sizeof(setup[0]); ++i) {
        status = control(dev, setup[i][0], setup[i][1], -1);
        if (status != HAL_OK) { goto fail; }
    }
    status = MAX7219_SetBrightness(dev, copy.brightness);
    if (status != HAL_OK) { goto fail; }
    status = MAX7219_Update(dev);
    if (status != HAL_OK) { goto fail; }
    status = MAX7219_Wakeup(dev);
    if (status != HAL_OK) { goto fail; }
    return HAL_OK;
fail:
    dev->_initialized = false;
    return status;
}

static uint8_t reverse_bits(uint8_t value)
{
    value = (uint8_t)((value >> 4) | (value << 4));
    value = (uint8_t)(((value & 0xccU) >> 2) | ((value & 0x33U) << 2));
    return (uint8_t)(((value & 0xaaU) >> 1) | ((value & 0x55U) << 1));
}

static void physical_rows(const MAX7219_HandleTypeDef *dev, uint8_t module, uint8_t *rows)
{
    const uint8_t *source = &dev->buffer[8U * module];
    uint8_t orientation = dev->_orientation[module];
    uint8_t x, y;
    if (orientation == MAX7219_ROTATE_0) { memcpy(rows, source, 8); return; }
    /* The common unrotated/180-degree mounts need only byte operations. */
    if ((orientation & 1U) == 0U) {
        bool half_turn = (orientation & 2U) != 0U;
        bool flip_x = ((orientation & MAX7219_MIRROR_X) != 0U) != half_turn;
        bool flip_y = ((orientation & MAX7219_MIRROR_Y) != 0U) != half_turn;
        for (y = 0; y < 8U; ++y) {
            uint8_t value = source[flip_y ? 7U - y : y];
            rows[y] = flip_x ? reverse_bits(value) : value;
        }
        return;
    }
    memset(rows, 0, 8);
    for (y = 0; y < 8U; ++y) {
        for (x = 0; x < 8U; ++x) {
            uint8_t px, py, sx, sy;
            if ((source[y] & (uint8_t)(0x80U >> x)) == 0U) { continue; }
            sx = (orientation & MAX7219_MIRROR_X) != 0U ? (uint8_t)(7U - x) : x;
            sy = (orientation & MAX7219_MIRROR_Y) != 0U ? (uint8_t)(7U - y) : y;
            switch (orientation & MAX7219_ROTATION_MASK) {
            case MAX7219_ROTATE_90: px = (uint8_t)(7U - sy); py = sx; break;
            case MAX7219_ROTATE_180: px = (uint8_t)(7U - sx); py = (uint8_t)(7U - sy); break;
            case MAX7219_ROTATE_270: px = sy; py = (uint8_t)(7U - sx); break;
            default: px = sx; py = sy; break;
            }
            rows[py] |= (uint8_t)(0x80U >> px);
        }
    }
}

HAL_StatusTypeDef MAX7219_Update(MAX7219_HandleTypeDef *dev)
{
    uint8_t next[MAX7219_MAX_MODULES * 8];
    Packet packet;
    uint8_t module, row, count;
    if (!ready(dev)) { return HAL_ERROR; }
    count = dev->_config.module_count;
    for (module = 0; module < count; ++module) {
        physical_rows(dev, module, &next[8U * module]);
    }
    if (dev->_invalid_rows == 0U && memcmp(next, dev->_sent, 8U * count) == 0) {
        return HAL_OK;
    }
    for (row = 0; row < 8U; ++row) {
        uint8_t mask = (uint8_t)(1U << row);
        bool changed = false;
        HAL_StatusTypeDef status;
        for (module = 0; module < count; ++module) {
            size_t index = 8U * module + row;
            bool dirty = (dev->_invalid_rows & mask) != 0U || next[index] != dev->_sent[index];
            packet_set(dev, &packet, module, dirty ? (uint8_t)(REG_DIGIT0 + row) : REG_NOOP,
                       dirty ? next[index] : 0U);
            changed = changed || dirty;
        }
        if (!changed) { continue; }
        status = transmit(dev, &packet);
        if (status != HAL_OK) { return status; }
        for (module = 0; module < count; ++module) {
            size_t index = 8U * module + row;
            dev->_sent[index] = next[index];
        }
        dev->_invalid_rows &= (uint8_t)~mask;
    }
    return HAL_OK;
}

HAL_StatusTypeDef MAX7219_Refresh(MAX7219_HandleTypeDef *dev)
{
    if (!ready(dev)) { return HAL_ERROR; }
    dev->_invalid_rows = 0xffU;
    return MAX7219_Update(dev);
}
HAL_StatusTypeDef MAX7219_Clear(MAX7219_HandleTypeDef *dev)
{
    MAX7219_ClearBuffer(dev);
    return MAX7219_Update(dev);
}
HAL_StatusTypeDef MAX7219_SetBrightness(MAX7219_HandleTypeDef *dev, uint8_t level)
{
    if (level > 15U) { return HAL_ERROR; }
    return control(dev, REG_INTENSITY, level, -1);
}
HAL_StatusTypeDef MAX7219_SetModuleBrightness(MAX7219_HandleTypeDef *dev, uint8_t module, uint8_t level)
{
    if (!ready(dev) || module >= dev->_config.module_count || level > 15U) { return HAL_ERROR; }
    return control(dev, REG_INTENSITY, level, module);
}
HAL_StatusTypeDef MAX7219_Shutdown(MAX7219_HandleTypeDef *dev) { return control(dev, REG_SHUTDOWN, 0, -1); }
HAL_StatusTypeDef MAX7219_Wakeup(MAX7219_HandleTypeDef *dev) { return control(dev, REG_SHUTDOWN, 1, -1); }
HAL_StatusTypeDef MAX7219_SetDisplayTest(MAX7219_HandleTypeDef *dev, bool enabled) { return control(dev, REG_TEST, enabled ? 1U : 0U, -1); }

HAL_StatusTypeDef MAX7219_SetOrientation(MAX7219_HandleTypeDef *dev, uint8_t orientation)
{
    if (!ready(dev) || (orientation & ~MAX7219_ORIENTATION_MASK) != 0U) { return HAL_ERROR; }
    memset(dev->_orientation, orientation, dev->_config.module_count);
    return HAL_OK;
}
HAL_StatusTypeDef MAX7219_SetModuleOrientation(MAX7219_HandleTypeDef *dev, uint8_t module, uint8_t orientation)
{
    if (!ready(dev) || module >= dev->_config.module_count ||
        (orientation & ~MAX7219_ORIENTATION_MASK) != 0U) { return HAL_ERROR; }
    dev->_orientation[module] = orientation;
    return HAL_OK;
}
uint16_t MAX7219_GetWidth(const MAX7219_HandleTypeDef *dev) { return ready(dev) ? (uint16_t)(8U * dev->_config.module_count) : 0U; }
uint8_t MAX7219_GetHeight(const MAX7219_HandleTypeDef *dev) { return ready(dev) ? 8U : 0U; }

void MAX7219_Fill(MAX7219_HandleTypeDef *dev, bool state)
{
    if (ready(dev)) { memset(dev->buffer, state ? 0xff : 0, 8U * dev->_config.module_count); }
}
void MAX7219_ClearBuffer(MAX7219_HandleTypeDef *dev) { MAX7219_Fill(dev, false); }
void MAX7219_Invert(MAX7219_HandleTypeDef *dev)
{
    size_t i;
    if (!ready(dev)) { return; }
    for (i = 0; i < 8U * dev->_config.module_count; ++i) { dev->buffer[i] ^= 0xffU; }
}

/* Widened coordinates keep intermediate x+width calculations safe. */
static void pixel(MAX7219_HandleTypeDef *dev, int32_t x, int32_t y, bool state)
{
    size_t index;
    uint8_t mask;
    if (x < 0 || x >= MAX7219_GetWidth(dev) || y < 0 || y >= 8) { return; }
    index = ((size_t)x / 8U) * 8U + (size_t)y;
    mask = (uint8_t)(0x80U >> ((uint32_t)x & 7U));
    if (state) { dev->buffer[index] |= mask; }
    else { dev->buffer[index] &= (uint8_t)~mask; }
}
void MAX7219_SetPixel(MAX7219_HandleTypeDef *dev, int16_t x, int16_t y, bool state) { pixel(dev, x, y, state); }
bool MAX7219_GetPixel(const MAX7219_HandleTypeDef *dev, int16_t x, int16_t y)
{
    if (x < 0 || x >= MAX7219_GetWidth(dev) || y < 0 || y >= 8) { return false; }
    return (dev->buffer[((size_t)x / 8U) * 8U + (size_t)y] & (uint8_t)(0x80U >> ((uint16_t)x & 7U))) != 0U;
}
void MAX7219_SetModuleRow(MAX7219_HandleTypeDef *dev, uint8_t module, uint8_t row, uint8_t value)
{
    if (ready(dev) && module < dev->_config.module_count && row < 8U) { dev->buffer[8U * module + row] = value; }
}
void MAX7219_SetRow(MAX7219_HandleTypeDef *dev, uint8_t row, uint8_t value)
{
    uint8_t module;
    if (!ready(dev) || row >= 8U) { return; }
    for (module = 0; module < dev->_config.module_count; ++module) { dev->buffer[8U * module + row] = value; }
}
void MAX7219_SetColumn(MAX7219_HandleTypeDef *dev, int16_t x, uint8_t value)
{
    uint8_t y;
    for (y = 0; y < 8U; ++y) { pixel(dev, x, y, (value & (1U << y)) != 0U); }
}

static void hline(MAX7219_HandleTypeDef *dev, int32_t x0, int32_t x1, int32_t y, bool state)
{
    int32_t width = MAX7219_GetWidth(dev);
    if (y < 0 || y >= 8 || x0 > x1) { return; }
    if (x0 < 0) { x0 = 0; }
    if (x1 >= width) { x1 = width - 1; }
    /* Whole-module horizontal spans are handled one byte at a time. */
    while (x0 <= x1) {
        uint8_t bit = (uint8_t)(x0 & 7);
        int32_t last = (x0 | 7) < x1 ? (x0 | 7) : x1;
        uint8_t mask = (uint8_t)((0xffU >> bit) & (0xffU << (7 - (last & 7))));
        size_t index = ((size_t)x0 / 8U) * 8U + (size_t)y;
        if (state) { dev->buffer[index] |= mask; }
        else { dev->buffer[index] &= (uint8_t)~mask; }
        x0 = last + 1;
    }
}

static unsigned outcode(int32_t x, int32_t y, int32_t width)
{
    return (x < 0 ? 1U : (x >= width ? 2U : 0U)) | (y < 0 ? 4U : (y >= 8 ? 8U : 0U));
}
void MAX7219_DrawLine(MAX7219_HandleTypeDef *dev, int16_t ax, int16_t ay, int16_t bx, int16_t by, bool state)
{
    int32_t x0 = ax, y0 = ay, x1 = bx, y1 = by;
    int32_t width = MAX7219_GetWidth(dev), dx, dy, sx, sy, error;
    if (width == 0) { return; }
    /* Clip before rasterizing; 64-bit products prevent intersection overflow. */
    for (;;) {
        unsigned c0 = outcode(x0, y0, width), c1 = outcode(x1, y1, width), c;
        int32_t x, y;
        if ((c0 | c1) == 0U) { break; }
        if ((c0 & c1) != 0U) { return; }
        c = c0 != 0U ? c0 : c1;
        if ((c & 12U) != 0U) {
            y = (c & 4U) != 0U ? 0 : 7;
            x = x0 + (int32_t)(((int64_t)x1 - x0) * (y - y0) / (y1 - y0));
        } else {
            x = (c & 1U) != 0U ? 0 : width - 1;
            y = y0 + (int32_t)(((int64_t)y1 - y0) * (x - x0) / (x1 - x0));
        }
        if (c == c0) { x0 = x; y0 = y; } else { x1 = x; y1 = y; }
    }
    dx = x1 >= x0 ? x1 - x0 : x0 - x1;
    dy = y1 >= y0 ? y0 - y1 : y1 - y0;
    sx = x0 < x1 ? 1 : -1; sy = y0 < y1 ? 1 : -1;
    error = dx + dy;
    for (;;) {
        int32_t twice = 2 * error;
        pixel(dev, x0, y0, state);
        if (x0 == x1 && y0 == y1) { break; }
        if (twice >= dy) { error += dy; x0 += sx; }
        if (twice <= dx) { error += dx; y0 += sy; }
    }
}
void MAX7219_FillRect(MAX7219_HandleTypeDef *dev, int16_t x, int16_t y, uint16_t width, uint16_t height, bool state)
{
    int32_t row, end = (int32_t)y + height;
    if (width == 0U || height == 0U) { return; }
    if (end > 8) { end = 8; }
    for (row = y < 0 ? 0 : y; row < end; ++row) { hline(dev, x, (int32_t)x + width - 1, row, state); }
}
void MAX7219_DrawRect(MAX7219_HandleTypeDef *dev, int16_t x, int16_t y, uint16_t width, uint16_t height, bool state)
{
    int32_t right = (int32_t)x + width - 1, bottom = (int32_t)y + height - 1, row;
    if (width == 0U || height == 0U) { return; }
    hline(dev, x, right, y, state); hline(dev, x, right, bottom, state);
    for (row = y < 0 ? 0 : y; row <= bottom && row < 8; ++row) {
        pixel(dev, x, row, state); pixel(dev, right, row, state);
    }
}
static void circle(MAX7219_HandleTypeDef *dev, int16_t cx, int16_t cy, uint16_t radius, bool state, bool filled)
{
    int32_t x = radius, y = 0, error = 1 - (int32_t)radius;
    if (!ready(dev) || (int32_t)cx + radius < 0 || (int32_t)cx - radius >= MAX7219_GetWidth(dev) ||
        (int32_t)cy + radius < 0 || (int32_t)cy - radius >= 8) { return; }
    while (x >= y) {
        if (filled) {
            hline(dev, cx - x, cx + x, cy + y, state); hline(dev, cx - x, cx + x, cy - y, state);
            hline(dev, cx - y, cx + y, cy + x, state); hline(dev, cx - y, cx + y, cy - x, state);
        } else {
            pixel(dev, cx + x, cy + y, state); pixel(dev, cx - x, cy + y, state);
            pixel(dev, cx + x, cy - y, state); pixel(dev, cx - x, cy - y, state);
            pixel(dev, cx + y, cy + x, state); pixel(dev, cx - y, cy + x, state);
            pixel(dev, cx + y, cy - x, state); pixel(dev, cx - y, cy - x, state);
        }
        ++y;
        if (error < 0) { error += 2 * y + 1; }
        else { --x; error += 2 * (y - x) + 1; }
    }
}
void MAX7219_DrawCircle(MAX7219_HandleTypeDef *dev, int16_t x, int16_t y, uint16_t radius, bool state) { circle(dev, x, y, radius, state, false); }
void MAX7219_FillCircle(MAX7219_HandleTypeDef *dev, int16_t x, int16_t y, uint16_t radius, bool state) { circle(dev, x, y, radius, state, true); }

HAL_StatusTypeDef MAX7219_SetBlendMode(MAX7219_HandleTypeDef *dev, MAX7219_BlendMode mode)
{
    if (!ready(dev) || (mode != MAX7219_REPLACE && mode != MAX7219_OR && mode != MAX7219_XOR)) { return HAL_ERROR; }
    dev->_blend = mode;
    return HAL_OK;
}
static void blend_pixel(MAX7219_HandleTypeDef *dev, int32_t x, int32_t y, bool state,
                        MAX7219_BlendMode blend)
{
    if (blend == MAX7219_REPLACE) { pixel(dev, x, y, state); }
    else if (state) {
        bool value = blend != MAX7219_XOR || !MAX7219_GetPixel(dev, (int16_t)x, (int16_t)y);
        pixel(dev, x, y, value);
    }
}
void MAX7219_DrawBitmap(MAX7219_HandleTypeDef *dev, int16_t x, int16_t y, uint16_t width, uint16_t height, const uint8_t *bitmap)
{
    int32_t px, py, x0 = x < 0 ? 0 : x, y0 = y < 0 ? 0 : y;
    int32_t x1 = (int32_t)x + width, y1 = (int32_t)y + height;
    size_t stride = ((size_t)width + 7U) / 8U;
    if (!ready(dev) || bitmap == NULL) { return; }
    if (x1 > MAX7219_GetWidth(dev)) { x1 = MAX7219_GetWidth(dev); }
    if (y1 > 8) { y1 = 8; }
    for (py = y0; py < y1; ++py) {
        for (px = x0; px < x1; ++px) {
            size_t sx = (size_t)(px - x);
            bool state = (bitmap[(size_t)(py - y) * stride + sx / 8U] & (0x80U >> (sx & 7U))) != 0U;
            blend_pixel(dev, px, py, state, dev->_blend);
        }
    }
}

HAL_StatusTypeDef MAX7219_SetFont(MAX7219_HandleTypeDef *dev, const MAX7219_Font *font)
{
    unsigned i;
    if (!ready(dev)) { return HAL_ERROR; }
    if (font != NULL) {
        if (font->data == NULL || font->first > font->last || font->width == 0U || font->height == 0U || font->height > 8U) { return HAL_ERROR; }
        if (font->widths != NULL) {
            for (i = 0; i <= (unsigned)font->last - font->first; ++i) {
                if (font->widths[i] == 0U || font->widths[i] > font->width) { return HAL_ERROR; }
            }
        }
    }
    dev->_font = font;
    return HAL_OK;
}
static int glyph_index(const MAX7219_Font *font, char c)
{
    unsigned code = (unsigned char)c;
    if (code < font->first || code > font->last) { code = (unsigned)'?'; }
    return code >= font->first && code <= font->last ? (int)(code - font->first) : -1;
}
static uint8_t char_width(const MAX7219_Font *font, char c)
{
    int index;
    if (font == NULL) { return 0; }
    index = glyph_index(font, c);
    if (index < 0) { return 0; }
    return font->widths != NULL ? font->widths[index] : font->width;
}
uint8_t MAX7219_GetCharWidth(const MAX7219_HandleTypeDef *dev, char c)
{
    return ready(dev) ? char_width(dev->_font, c) : 0U;
}
uint16_t MAX7219_GetStringWidth(const MAX7219_HandleTypeDef *dev, const char *text)
{
    uint32_t width = 0;
    if (!ready(dev) || dev->_font == NULL || text == NULL) { return 0; }
    while (*text != '\0') {
        width += MAX7219_GetCharWidth(dev, *text++);
        if (*text != '\0') { width += dev->_font->spacing; }
        if (width >= UINT16_MAX) { return UINT16_MAX; }
    }
    return (uint16_t)width;
}
static void draw_char(MAX7219_HandleTypeDef *dev, int32_t x, int32_t y, char c,
                      const MAX7219_Font *font, MAX7219_BlendMode blend)
{
    int index;
    uint8_t width;
    int32_t px, py, x0, x1, y0, y1;
    if (font == NULL) { return; }
    index = glyph_index(font, c);
    if (index < 0) { return; }
    width = char_width(font, c);
    x0 = x < 0 ? 0 : x; x1 = x + width;
    y0 = y < 0 ? 0 : y; y1 = y + font->height;
    if (x1 > MAX7219_GetWidth(dev)) { x1 = MAX7219_GetWidth(dev); }
    if (y1 > 8) { y1 = 8; }
    for (px = x0; px < x1; ++px) {
        uint8_t column = font->data[(size_t)index * font->width + (size_t)(px - x)];
        for (py = y0; py < y1; ++py) { blend_pixel(dev, px, py, (column & (1U << (py - y))) != 0U, blend); }
    }
}
void MAX7219_DrawChar(MAX7219_HandleTypeDef *dev, int16_t x, int16_t y, char c)
{
    if (ready(dev)) { draw_char(dev, x, y, c, dev->_font, dev->_blend); }
}
static void draw_string(MAX7219_HandleTypeDef *dev, int16_t x, int16_t y, const char *text,
                        const MAX7219_Font *font, MAX7219_BlendMode blend)
{
    int32_t cursor = x;
    if (font == NULL || text == NULL || y >= 8 || (int32_t)y + font->height <= 0) { return; }
    while (*text != '\0' && cursor < MAX7219_GetWidth(dev)) {
        int32_t row;
        draw_char(dev, cursor, y, *text, font, blend);
        cursor += char_width(font, *text++);
        if (*text == '\0') { break; }
        if (blend == MAX7219_REPLACE) {
            for (row = y < 0 ? 0 : y; row < (int32_t)y + font->height && row < 8; ++row) {
                hline(dev, cursor, cursor + font->spacing - 1, row, false);
            }
        }
        cursor += font->spacing;
    }
}
void MAX7219_DrawString(MAX7219_HandleTypeDef *dev, int16_t x, int16_t y, const char *text)
{
    if (ready(dev)) { draw_string(dev, x, y, text, dev->_font, dev->_blend); }
}

void MAX7219_ShiftLeft(MAX7219_HandleTypeDef *dev)
{
    uint8_t m, row;
    if (!ready(dev)) { return; }
    for (row = 0; row < 8U; ++row) {
        uint8_t carry = 0;
        for (m = dev->_config.module_count; m > 0U; --m) {
            size_t i = 8U * (m - 1U) + row;
            uint8_t next_carry = (uint8_t)(dev->buffer[i] >> 7);
            dev->buffer[i] = (uint8_t)((dev->buffer[i] << 1) | carry);
            carry = next_carry;
        }
    }
}
void MAX7219_ShiftRight(MAX7219_HandleTypeDef *dev)
{
    uint8_t m, row;
    if (!ready(dev)) { return; }
    for (row = 0; row < 8U; ++row) {
        uint8_t carry = 0;
        for (m = 0; m < dev->_config.module_count; ++m) {
            size_t i = 8U * m + row;
            uint8_t next_carry = (uint8_t)(dev->buffer[i] << 7);
            dev->buffer[i] = (uint8_t)((dev->buffer[i] >> 1) | carry);
            carry = next_carry;
        }
    }
}
void MAX7219_ShiftUp(MAX7219_HandleTypeDef *dev)
{
    uint8_t m;
    if (!ready(dev)) { return; }
    for (m = 0; m < dev->_config.module_count; ++m) {
        uint8_t *rows = &dev->buffer[8U * m];
        memmove(rows, rows + 1, 7); rows[7] = 0;
    }
}
void MAX7219_ShiftDown(MAX7219_HandleTypeDef *dev)
{
    uint8_t m;
    if (!ready(dev)) { return; }
    for (m = 0; m < dev->_config.module_count; ++m) {
        uint8_t *rows = &dev->buffer[8U * m];
        memmove(rows + 1, rows, 7); rows[0] = 0;
    }
}

HAL_StatusTypeDef MAX7219_ScrollStart(MAX7219_ScrollTypeDef *scroll, MAX7219_HandleTypeDef *dev,
    const char *text, int16_t y, uint32_t interval_ms, bool repeat, uint32_t now)
{
    uint16_t width;
    if (scroll == NULL || !ready(dev) || dev->_font == NULL || text == NULL || *text == '\0' || interval_ms == 0U) { return HAL_ERROR; }
    width = MAX7219_GetStringWidth(dev, text);
    if (width == 0U || width > INT16_MAX) { return HAL_ERROR; }
    scroll->dev = dev; scroll->text = text;
    scroll->font = dev->_font; scroll->blend = dev->_blend;
    scroll->x = (int16_t)MAX7219_GetWidth(dev); scroll->y = y; scroll->width = width;
    scroll->interval_ms = interval_ms; scroll->last_tick = now - interval_ms;
    scroll->repeat = repeat; scroll->active = true;
    return HAL_OK;
}
HAL_StatusTypeDef MAX7219_ScrollStep(MAX7219_ScrollTypeDef *scroll, uint32_t now)
{
    HAL_StatusTypeDef status;
    if (scroll == NULL) { return HAL_ERROR; }
    if (!scroll->active) { return HAL_OK; }
    if (!ready(scroll->dev) || scroll->font == NULL) { return HAL_ERROR; }
    if ((uint32_t)(now - scroll->last_tick) < scroll->interval_ms) { return HAL_OK; }
    MAX7219_ClearBuffer(scroll->dev);
    draw_string(scroll->dev, scroll->x, scroll->y, scroll->text, scroll->font, scroll->blend);
    status = MAX7219_Update(scroll->dev);
    if (status != HAL_OK) { return status; }
    scroll->last_tick = now;
    if (scroll->x <= -(int32_t)scroll->width) {
        if (scroll->repeat) { scroll->x = (int16_t)MAX7219_GetWidth(scroll->dev); }
        else { scroll->active = false; }
    } else { --scroll->x; }
    return HAL_OK;
}
void MAX7219_ScrollStop(MAX7219_ScrollTypeDef *scroll)
{
    if (scroll != NULL) { scroll->active = false; }
}

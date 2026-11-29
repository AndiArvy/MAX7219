/* MAX7219 matrix driver: independent display instances, no heap allocation.
 * Protocol reference:
 * https://www.analog.com/media/en/technical-documentation/data-sheets/MAX7219-MAX7221.pdf
 */
#ifndef INC_MAX7219_H_
#define INC_MAX7219_H_

#include <stdbool.h>
#include <stdint.h>
#include "fonts.h"
#ifndef MAX7219_HAL_HEADER
#define MAX7219_HAL_HEADER "stm32f1xx_hal.h"
#endif
#include MAX7219_HAL_HEADER

/* Set project-wide, identically in all translation units. Each slot costs
 * 17 bytes per handle. Instances may use fewer modules than this capacity. */
#ifndef MAX7219_MAX_MODULES
#define MAX7219_MAX_MODULES 8
#endif
#if MAX7219_MAX_MODULES < 1 || MAX7219_MAX_MODULES > 32
#error "MAX7219_MAX_MODULES must be between 1 and 32"
#endif

#ifdef __cplusplus
extern "C" {
#endif

/* Mirror logical coordinates FIRST, then rotate clockwise. Flags may be OR'ed. */
typedef enum {
    MAX7219_ROTATE_0 = 0, MAX7219_ROTATE_90 = 1,
    MAX7219_ROTATE_180 = 2, MAX7219_ROTATE_270 = 3,
    MAX7219_MIRROR_X = 4, MAX7219_MIRROR_Y = 8
} MAX7219_Orientation;

#define MAX7219_ROTATION_MASK 0x03U
#define MAX7219_MIRROR_MASK 0x0CU
#define MAX7219_ORIENTATION_MASK (MAX7219_ROTATION_MASK | MAX7219_MIRROR_MASK)

typedef enum {
    MAX7219_REPLACE = 0, /* Both lit and unlit source pixels overwrite. */
    MAX7219_OR,          /* Only lit source pixels are drawn. */
    MAX7219_XOR          /* Only lit source pixels are toggled. */
} MAX7219_BlendMode;

typedef struct {
    SPI_HandleTypeDef *spi;
    GPIO_TypeDef *cs_port;
    uint16_t cs_pin;
    uint8_t module_count; /* 1..MAX7219_MAX_MODULES, horizontal arrangement. */
    uint8_t orientation; /* Rotation OR'ed with optional mirror flags. */
    bool reverse_chain; /* false: leftmost logical module is nearest MCU DIN. */
    uint8_t brightness; /* 0..15. Zero is minimum brightness, NOT power off. */
    uint32_t timeout_ms; /* Per transaction; 0 selects 10 ms. */
} MAX7219_Config;

typedef struct {
    /* Public drawing buffer: buffer[module * 8 + row], bit 7 is leftmost.
     * Direct edits are supported. Coordinates precede orientation mapping. */
    uint8_t buffer[MAX7219_MAX_MODULES * 8];
    /* Internal state: access through the API. */
    MAX7219_Config _config;
    const MAX7219_Font *_font;
    uint8_t _sent[MAX7219_MAX_MODULES * 8];
    uint8_t _orientation[MAX7219_MAX_MODULES];
    uint8_t _invalid_rows;
    bool _initialized;
    MAX7219_BlendMode _blend;
} MAX7219_HandleTypeDef;

/* Zero-initialize handles; initialize HAL SPI/GPIO before Init.
 * SPI: master, MSB first, 8/16-bit words, software NSS, TI mode disabled,
 * rising-edge sampling (mode 0 or 3), <=10 MHz. CS idles high.
 * MAX7219_HAL_HEADER can select another STM32 family's HAL header.
 * Init copies config, configures ALL chips, clears RAM in shutdown, then wakes.
 * Init failure requires a successful Init retry before using the handle.
 * IO is synchronous; HAL_OK/HAL_ERROR/HAL_BUSY/HAL_TIMEOUT propagate.
 * Invalid arguments return HAL_ERROR. No heap, delays, or global mutable state.
 * Serialize access to a handle AND a shared SPI bus externally; no ISR calls.
 * Do not draw or change the SPI configuration while a transfer is running.
 * MAX7219 shifts even with LOAD high: other shared-bus slaves must tolerate
 * clocks while deselected. Each transaction sends the complete MAX7219 chain.
 * A timeout/error can latch a partial command: reinitialize the display after
 * recovering the HAL bus. HAL_BUSY can be retried once the bus is available.
 */
HAL_StatusTypeDef MAX7219_Init(MAX7219_HandleTypeDef *dev, const MAX7219_Config *config);
HAL_StatusTypeDef MAX7219_Update(MAX7219_HandleTypeDef *dev);
/* Resend all rows. After a power cycle/partial transfer, use Init instead. */
HAL_StatusTypeDef MAX7219_Refresh(MAX7219_HandleTypeDef *dev);
HAL_StatusTypeDef MAX7219_Clear(MAX7219_HandleTypeDef *dev); /* Clear + Update. */
HAL_StatusTypeDef MAX7219_SetBrightness(MAX7219_HandleTypeDef *dev, uint8_t level);
HAL_StatusTypeDef MAX7219_SetModuleBrightness(MAX7219_HandleTypeDef *dev, uint8_t module, uint8_t level);
HAL_StatusTypeDef MAX7219_Shutdown(MAX7219_HandleTypeDef *dev);
HAL_StatusTypeDef MAX7219_Wakeup(MAX7219_HandleTypeDef *dev);
/* Test overrides shutdown/intensity: use briefly, then disable. */
HAL_StatusTypeDef MAX7219_SetDisplayTest(MAX7219_HandleTypeDef *dev, bool enabled);
/* Orientation changes take effect on the next Update. */
HAL_StatusTypeDef MAX7219_SetOrientation(MAX7219_HandleTypeDef *dev, uint8_t orientation);
HAL_StatusTypeDef MAX7219_SetModuleOrientation(MAX7219_HandleTypeDef *dev, uint8_t module, uint8_t orientation);
uint16_t MAX7219_GetWidth(const MAX7219_HandleTypeDef *dev);
uint8_t MAX7219_GetHeight(const MAX7219_HandleTypeDef *dev);

/* Drawing touches RAM only: compose a frame, then Update once. Top-left is
 * (0,0), x increases right and y down. Drawing clips to the display bounds.
 * Width/height are pixel counts; negative coordinates allow partial objects. */
void MAX7219_ClearBuffer(MAX7219_HandleTypeDef *dev);
void MAX7219_Fill(MAX7219_HandleTypeDef *dev, bool state);
void MAX7219_Invert(MAX7219_HandleTypeDef *dev);
void MAX7219_SetPixel(MAX7219_HandleTypeDef *dev, int16_t x, int16_t y, bool state);
bool MAX7219_GetPixel(const MAX7219_HandleTypeDef *dev, int16_t x, int16_t y);
/* Row/column/module functions operate in logical framebuffer space;
 * orientation is applied only during transmission. */
void MAX7219_SetRow(MAX7219_HandleTypeDef *dev, uint8_t row, uint8_t value); /* All modules. */
void MAX7219_SetModuleRow(MAX7219_HandleTypeDef *dev, uint8_t module, uint8_t row, uint8_t value);
void MAX7219_SetColumn(MAX7219_HandleTypeDef *dev, int16_t x, uint8_t value); /* Bit 0 = top. */
void MAX7219_DrawLine(MAX7219_HandleTypeDef *dev, int16_t x0, int16_t y0, int16_t x1, int16_t y1, bool state);
void MAX7219_DrawRect(MAX7219_HandleTypeDef *dev, int16_t x, int16_t y, uint16_t width, uint16_t height, bool state);
void MAX7219_FillRect(MAX7219_HandleTypeDef *dev, int16_t x, int16_t y, uint16_t width, uint16_t height, bool state);
void MAX7219_DrawCircle(MAX7219_HandleTypeDef *dev, int16_t x, int16_t y, uint16_t radius, bool state);
void MAX7219_FillCircle(MAX7219_HandleTypeDef *dev, int16_t x, int16_t y, uint16_t radius, bool state);

/* Blend affects text/bitmaps only; default REPLACE. Bitmap format: row-major,
 * MSB-first, each row padded to ceil(width/8) bytes. Caller supplies at least
 * ceil(width/8)*height readable bytes. Source must not alias dev->buffer. */
HAL_StatusTypeDef MAX7219_SetBlendMode(MAX7219_HandleTypeDef *dev, MAX7219_BlendMode mode);
void MAX7219_DrawBitmap(MAX7219_HandleTypeDef *dev, int16_t x, int16_t y, uint16_t width, uint16_t height, const uint8_t *bitmap);

/* Init selects no font. Font/arrays must stay alive; NULL disables text.
 * Single-line ASCII; unsupported bytes use '?' if available, otherwise no glyph.
 * REPLACE paints glyph cells and inter-character spacing, no trailing space.
 * Measured width excludes trailing spacing and saturates at UINT16_MAX. */
HAL_StatusTypeDef MAX7219_SetFont(MAX7219_HandleTypeDef *dev, const MAX7219_Font *font);
void MAX7219_DrawChar(MAX7219_HandleTypeDef *dev, int16_t x, int16_t y, char c);
void MAX7219_DrawString(MAX7219_HandleTypeDef *dev, int16_t x, int16_t y, const char *text);
uint8_t MAX7219_GetCharWidth(const MAX7219_HandleTypeDef *dev, char c);
uint16_t MAX7219_GetStringWidth(const MAX7219_HandleTypeDef *dev, const char *text);

/* One-pixel shifts cross module boundaries; vacated pixels are cleared. */
void MAX7219_ShiftLeft(MAX7219_HandleTypeDef *dev);
void MAX7219_ShiftRight(MAX7219_HandleTypeDef *dev);
void MAX7219_ShiftUp(MAX7219_HandleTypeDef *dev);
void MAX7219_ShiftDown(MAX7219_HandleTypeDef *dev);

/* Nonblocking scrolling: one state per animation. Owns the entire framebuffer
 * while active. Start captures the selected font pointer and blend mode;
 * later SetFont/SetBlendMode calls do not affect the animation. Keep text,
 * captured font descriptor, and font arrays alive/unchanged until stopping.
 * Call Step regularly with HAL_GetTick; at most one frame per due call.
 * HAL_BUSY leaves position/time unchanged for retry. Tick rollover is handled.
 * Text width <=32767 pixels. Stop leaves the current frame visible.
 * Zero-initialize animation states before use. */
typedef struct {
    MAX7219_HandleTypeDef *dev;
    const char *text;
    const MAX7219_Font *font;
    MAX7219_BlendMode blend;
    int16_t x, y;
    uint16_t width;
    uint32_t interval_ms, last_tick;
    bool repeat, active;
} MAX7219_ScrollTypeDef;
HAL_StatusTypeDef MAX7219_ScrollStart(MAX7219_ScrollTypeDef *scroll, MAX7219_HandleTypeDef *dev,
    const char *text, int16_t y, uint32_t interval_ms, bool repeat, uint32_t now);
HAL_StatusTypeDef MAX7219_ScrollStep(MAX7219_ScrollTypeDef *scroll, uint32_t now);
void MAX7219_ScrollStop(MAX7219_ScrollTypeDef *scroll);

/* Example, after HAL peripheral initialization:
 *   static MAX7219_HandleTypeDef display1, display2, display3;
 *   MAX7219_Config cfg = {
 *       .spi = &hspi1, .cs_port = GPIOA, .cs_pin = GPIO_PIN_4,
 *       .module_count = 4, .orientation = MAX7219_ROTATE_180,
 *       .reverse_chain = false, .brightness = 1, .timeout_ms = 10
 *   };
 *   if (MAX7219_Init(&display1, &cfg) != HAL_OK) { Error_Handler(); }
 *   if (MAX7219_SetFont(&display1, &MAX7219_Font5x7) != HAL_OK) { Error_Handler(); }
 *   MAX7219_DrawString(&display1, 0, 0, "TEST");
 *   if (MAX7219_Update(&display1) != HAL_OK) { Error_Handler(); }
 *   // Illustrative pins/peripherals: replace these with your board's wiring.
 *   cfg.spi = &hspi2; cfg.cs_port = GPIOB; cfg.cs_pin = GPIO_PIN_12;
 *   cfg.module_count = 1;
 *   if (MAX7219_Init(&display2, &cfg) != HAL_OK) { Error_Handler(); }
 *   cfg.spi = &hspi3; cfg.cs_port = GPIOC; cfg.cs_pin = GPIO_PIN_0;
 *   cfg.module_count = 8;
 *   if (MAX7219_Init(&display3, &cfg) != HAL_OK) { Error_Handler(); }
 *   // Use only SPI peripherals available on your MCU. If fewer exist, share
 *   // one SPI with separate CS pins and serialize access. Each Init copies cfg.
 *   // Old reverse-row + reverse8 mapping corresponds to ROTATE_180.
 *
 * Scrolling display1 without blocking application scheduling:
 *   static MAX7219_ScrollTypeDef marquee;
 *   if (MAX7219_ScrollStart(&marquee, &display1, "HELLO", 0, 75,
 *                           true, HAL_GetTick()) != HAL_OK) { Error_Handler(); }
 *   // In the application loop (run other application work between calls):
 *   HAL_StatusTypeDef status = MAX7219_ScrollStep(&marquee, HAL_GetTick());
 *   if (status != HAL_OK && status != HAL_BUSY) { Error_Handler(); }
 *   // Use a separate marquee state for each independently scrolling display.
 *
 * No double-buffer switch: compose in buffer, Update synchronously, then draw
 * the next frame. _sent detects changes; it is not a drawable back buffer.
 * MAX7219 latches one register at a time; software double buffering cannot make
 * the eight row transfers atomic. DMA/ISR-driven output needs a separate API.
 */

#ifdef __cplusplus
}
#endif
#endif /* INC_MAX7219_H_ */

#include "MAX7219.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static SPI_HandleTypeDef spi;
static GPIO_TypeDef port;
static HAL_StatusTypeDef next_status;
static unsigned transfers;
static GPIO_PinState cs = GPIO_PIN_SET;

void HAL_GPIO_WritePin(GPIO_TypeDef *gpio, uint16_t pin, GPIO_PinState state)
{
    assert(gpio == &port && pin == 1U);
    cs = state;
}

HAL_StatusTypeDef HAL_SPI_Transmit(SPI_HandleTypeDef *bus, uint8_t *data,
                                 uint16_t length, uint32_t timeout)
{
    HAL_StatusTypeDef status = next_status;
    assert(bus == &spi && data != NULL && length == 2U && timeout != 0U);
    assert(cs == GPIO_PIN_RESET);
    ++transfers;
    next_status = HAL_OK;
    return status;
}

/* Different widths, heights and spacing catch use of the current font. */
static const uint8_t data_a[] = {0x05, 0x02, 0x07, 0x01};
static const uint8_t widths_a[] = {2, 1};
static const MAX7219_Font font_a = {data_a, widths_a, 'A', 'B', 2, 3, 1};
static const uint8_t data_b[] = {0x1f};
static const MAX7219_Font font_b = {data_b, NULL, 'A', 'A', 1, 5, 0};

static MAX7219_Config config(void)
{
    MAX7219_Config cfg = {0};
    cfg.spi = &spi;
    cfg.cs_port = &port;
    cfg.cs_pin = 1;
    cfg.module_count = 1;
    return cfg;
}

static void scroll_state(void)
{
    MAX7219_Config cfg = config();
    MAX7219_HandleTypeDef dev = {0}, reference = {0};
    MAX7219_ScrollTypeDef scroll = {0};
    const MAX7219_BlendMode blends[] = {MAX7219_REPLACE, MAX7219_OR, MAX7219_XOR};
    uint32_t now = UINT32_MAX - 3U;
    unsigned mode;
    assert(MAX7219_Init(&dev, &cfg) == HAL_OK);
    assert(MAX7219_Init(&reference, &cfg) == HAL_OK);
    for (mode = 0; mode < 3U; ++mode) {
        assert(MAX7219_SetFont(&dev, &font_a) == HAL_OK);
        assert(MAX7219_SetBlendMode(&dev, blends[mode]) == HAL_OK);
        assert(MAX7219_SetFont(&reference, &font_a) == HAL_OK);
        assert(MAX7219_SetBlendMode(&reference, blends[mode]) == HAL_OK);
        assert(MAX7219_ScrollStart(&scroll, &dev, "AB", -1, 10, false, now) == HAL_OK);
        assert(scroll.font == &font_a && scroll.blend == blends[mode]);
        assert(scroll.width == 4U);
        while (scroll.active) {
            const MAX7219_Font *current = scroll.x % 2 == 0 ? &font_b : NULL;
            MAX7219_BlendMode blend = blends[(mode + 1U) % 3U];
            unsigned before;
            assert(MAX7219_SetFont(&dev, current) == HAL_OK);
            assert(MAX7219_SetBlendMode(&dev, blend) == HAL_OK);
            MAX7219_ClearBuffer(&reference);
            MAX7219_DrawString(&reference, scroll.x, -1, "AB");
            assert(MAX7219_ScrollStep(&scroll, now) == HAL_OK);
            assert(memcmp(dev.buffer, reference.buffer, 8) == 0);
            assert(dev._font == current && dev._blend == blend);
            before = transfers;
            assert(MAX7219_ScrollStep(&scroll, now + 9U) == HAL_OK);
            assert(transfers == before);
            now += 10U; /* Includes tick rollover. */
        }
        assert(MAX7219_SetFont(&dev, &font_b) == HAL_OK);
        MAX7219_ClearBuffer(&dev);
        MAX7219_DrawChar(&dev, 0, 0, 'A');
        assert(MAX7219_GetPixel(&dev, 0, 4));
        MAX7219_DrawChar(&dev, 0, 0, 'A');
        assert(MAX7219_GetPixel(&dev, 0, 4) == (dev._blend != MAX7219_XOR));
    }

    /* Restart captures the new selection. A failed transfer never changes it. */
    assert(MAX7219_SetFont(&dev, &font_a) == HAL_OK);
    assert(MAX7219_ScrollStart(&scroll, &dev, "AB", 0, 10, true, now) == HAL_OK);
    assert(MAX7219_SetFont(&dev, &font_b) == HAL_OK);
    assert(MAX7219_SetBlendMode(&dev, MAX7219_XOR) == HAL_OK);
    assert(MAX7219_ScrollStart(&scroll, &dev, "A", 0, 10, true, now) == HAL_OK);
    assert(scroll.font == &font_b && scroll.blend == MAX7219_XOR && scroll.width == 1U);
    assert(MAX7219_SetFont(&dev, NULL) == HAL_OK);
    assert(MAX7219_SetBlendMode(&dev, MAX7219_OR) == HAL_OK);
    scroll.x = 0;
    MAX7219_ClearBuffer(&dev);
    assert(MAX7219_Refresh(&dev) == HAL_OK);
    next_status = HAL_BUSY;
    assert(MAX7219_ScrollStep(&scroll, now) == HAL_BUSY);
    assert(scroll.x == 0 && scroll.last_tick == now - 10U);
    assert(dev._font == NULL && dev._blend == MAX7219_OR && cs == GPIO_PIN_SET);
    assert(MAX7219_ScrollStep(&scroll, now) == HAL_OK && scroll.x == -1);
    assert(MAX7219_GetPixel(&dev, 0, 4));
    next_status = HAL_TIMEOUT;
    assert(MAX7219_ScrollStep(&scroll, now + 10U) == HAL_TIMEOUT);
    assert(scroll.x == -1 && scroll.last_tick == now);
    assert(dev._font == NULL && dev._blend == MAX7219_OR && cs == GPIO_PIN_SET);
    assert(MAX7219_ScrollStep(&scroll, now + 10U) == HAL_ERROR);
    MAX7219_ScrollStop(&scroll);
}

static void orientation_masks(void)
{
    MAX7219_HandleTypeDef dev = {0};
    MAX7219_Config cfg = config();
    unsigned value;
    assert(MAX7219_ROTATION_MASK == (MAX7219_ROTATE_90 | MAX7219_ROTATE_180));
    assert(MAX7219_MIRROR_MASK == (MAX7219_MIRROR_X | MAX7219_MIRROR_Y));
    for (value = 0; value <= UINT8_MAX; ++value) {
        HAL_StatusTypeDef expected = value <= 15U ? HAL_OK : HAL_ERROR;
        cfg.orientation = (uint8_t)value;
        assert(MAX7219_Init(&dev, &cfg) == expected);
        cfg.orientation = 0;
        assert(MAX7219_Init(&dev, &cfg) == HAL_OK);
        assert(MAX7219_SetOrientation(&dev, (uint8_t)value) == expected);
        assert(MAX7219_SetModuleOrientation(&dev, 0, (uint8_t)value) == expected);
    }
}

int main(void)
{
    scroll_state();
    orientation_masks();
    puts("PASS: scrolling snapshots, drawing state, retries, tick rollover, orientation validation");
    return 0;
}

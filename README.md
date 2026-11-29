# MAX7219 Matrix Library for STM32

[![License: MIT](https://img.shields.io/badge/driver-MIT-blue)](LICENSE) ![STM32 HAL SPI](https://img.shields.io/badge/STM32-HAL%20SPI-1769aa) [![Sponsor AndiArvy](https://img.shields.io/badge/GitHub%20Sponsors-AndiArvy-ea4aaa?logo=githubsponsors)](https://github.com/sponsors/AndiArvy)

A C library for a single 8×8 LED matrix, a horizontal chain of matrices, or several independent displays. Each display has its own SPI connection, CS pin, framebuffer, font, and orientation settings.

Drawing changes RAM. Call `MAX7219_Update()` to send the completed frame. The driver uses synchronous STM32 HAL SPI transfers and fixed memory, with no heap allocation.

## Contents

- [Running the main demo](#running-the-main-demo)
- [Build setup](#build-setup)
- [SPI and wiring](#spi-and-wiring)
- [Quick start](#quick-start)
- [Configuration](#configuration)
- [Multiple displays](#multiple-displays)
- [Coordinates and orientation](#coordinates-and-orientation)
- [Drawing and updating](#drawing-and-updating)
- [Bitmaps and blending](#bitmaps-and-blending)
- [Fonts and text](#fonts-and-text)
- [Scrolling](#scrolling)
- [Brightness and power](#brightness-and-power)
- [Errors and recovery](#errors-and-recovery)
- [Memory and performance](#memory-and-performance)
- [Double buffering](#double-buffering)
- [API reference](#api-reference)
- [Troubleshooting](#troubleshooting)
- [Scope and validation](#scope-and-validation)

## Running the main demo

[main.c](Core/Src/main.c) contains a sequential demo for the existing four-module
chain: SPI1, PA5/SCK, PA7/MOSI, and PA4/CS. Its 180-degree orientation and chain
order reproduce the original experiment's row/bit reversal. SPI uses 16-bit
words, mode 0, and the existing 9 MHz clock. CS starts high; these settings are
also saved in the CubeMX project.

All demo declarations and application logic are inside `main()`. There is one
library display handle, one scrolling handle, a configuration, and the bitmap
and custom-font data. The `while (1)` loop uses direct library calls, ordinary
`for`/`while` loops, and `HAL_Delay()`. There are no demo helper functions,
scene enums, scheduler, or extra wrapper structs.

The demo still calls **all 40 public library functions**. The numbered blocks
run in order and repeat:

1. Center text using the 5×7 font and force a full refresh.
2. Show the 3×5 font and custom proportional digits.
3. Draw a character label on each module.
4. Read/toggle pixels over a dotted row.
5. Scan rows and set individual module rows.
6. Scan columns across the chain.
7. Draw lines, outlined/filled rectangles, and outlined/filled circles.
8. Fill and invert the display.
9. Draw a bitmap on every module.
10. Compare replace, OR, and XOR blending.
11. Shift the image left, right, up, and down.
12. Rotate individual modules.
13. Mirror the display and restore its normal orientation.
14. Change whole-chain and per-module brightness.
15. Shutdown/wakeup, optional hardware test, and clearing.
16. Start scrolling in 5x7, then select 3x5 and show a small `A`. Poll the
    animation to show that the message still uses 5x7, then draw another small
    `A` without selecting a font again. The display retains its 3x5 selection.

Edit the local initializers in `main()`, in the `USER CODE BEGIN 1` block.
The configuration is declared `const`; change its initializer rather than
assigning to its fields later:

| Value | Default | Purpose |
| --- | --- | --- |
| `config.module_count` | `4` | Actual connected module count |
| `config.spi` | `&hspi1` | Initialized SPI peripheral |
| `config.cs_port`, `config.cs_pin` | `CS_GPIO_Port`, `CS_Pin` | CS GPIO from the board configuration |
| `config.orientation` | `MAX7219_ROTATE_180` | Original module mounting |
| `config.reverse_chain` | `false` | Original electrical module order |
| `config.brightness` | `1` | Normal intensity |
| `max_brightness` | `4` | Fade upper limit; keep within 0–15 |
| `run_display_test` | `false` | Enable a brief all-LED diagnostic |

The hardware test overrides brightness and is disabled by default. Both
built-in fonts must remain enabled for this full demo. Setting the module
count to 1 also works; long static strings are clipped, while scrolling still
shows the whole message.

Timing is intentionally blocking and easy to follow: change the adjacent
`HAL_Delay()` calls to adjust each example. The scrolling block polls
`MAX7219_ScrollStep()` with `HAL_GetTick()` and a 1 ms delay until
`scroll.active` becomes false. There is no concurrent display scheduler in
this demo; see [Multiple displays](#multiple-displays) for independent handles.

The demo calls the library directly and ignores return statuses to keep the
function sequence clear. Generated clock/SPI initialization checks remain in
place. See [Errors and recovery](#errors-and-recovery) for application error
handling.

From the project root, configure and build using the Debug preset. Install
CMake 3.22 or newer, Ninja, and the ARM GNU toolchain; make `cmake`, `ninja`,
and `arm-none-eabi-gcc` available on PATH:

~~~sh
cmake --preset Debug
cmake --build --preset Debug
~~~

The configure step creates the build directory on a fresh checkout. After
configuration, normal edits only require the build command.

Flash the generated `build/Debug/MAX7219.elf` using your usual STM32
programming tool. This file is a local build output, not a tracked repository
file. CMake already includes both library sources. The main demo
has been built and simulated; it has not been flashed or tested on hardware here.

## Build setup

| File | Purpose |
| --- | --- |
| [Core/Inc/MAX7219.h](Core/Inc/MAX7219.h) | Driver types, configuration, and public API |
| [Core/Src/MAX7219.c](Core/Src/MAX7219.c) | SPI transfers, graphics, and scrolling |
| [Core/Inc/fonts.h](Core/Inc/fonts.h) | Font format and declarations |
| [Core/Src/fonts.c](Core/Src/fonts.c) | Built-in 3×5 and 5×7 font data |

Compile both source files and add `Core/Inc` to your include paths. Compile each source only once. Enable the STM32 HAL SPI and GPIO components in your project.

The current project already includes the sources below. When integrating the
library into another CMake project, add them after creating the firmware target,
substituting its actual name if it differs from `${PROJECT_NAME}`:

~~~cmake
target_sources(${PROJECT_NAME} PRIVATE
    Core/Src/MAX7219.c
    Core/Src/fonts.c
)
target_include_directories(${PROJECT_NAME} PRIVATE Core/Inc)
~~~

The headers support C++ callers through `extern "C"`. Compile the library sources as C. Examples below use C99-style designated initializers.

### Build-time options

| Definition | Default | Meaning |
| --- | --- | --- |
| `MAX7219_MAX_MODULES` | `8` | Capacity per display handle, from 1 through 32 |
| `MAX7219_ENABLE_FONT_3X5` | `1` | Set to 0 to omit the built-in 3×5 font |
| `MAX7219_ENABLE_FONT_5X7` | `1` | Set to 0 to omit the built-in 5×7 font |
| `MAX7219_HAL_HEADER` | `"stm32f1xx_hal.h"` | HAL header included by the driver |

Apply definitions consistently to the library and every source including its headers. Changing the capacity only in your application produces incompatible handle layouts.

For example, a project with at most four modules in any one chain can use:

~~~cmake
target_compile_definitions(${PROJECT_NAME} PRIVATE
    MAX7219_MAX_MODULES=4
)
~~~

Keep both fonts enabled for the supplied main demo. In an application that
does not use the 3×5 font, you can additionally define
`MAX7219_ENABLE_FONT_3X5=0`. Remove calls referencing that font before disabling
it. Apply the same rule to `MAX7219_ENABLE_FONT_5X7`.

For another STM32 family, select its HAL header as a quoted string:

~~~cmake
target_compile_definitions(${PROJECT_NAME} PRIVATE
    MAX7219_HAL_HEADER=\"stm32f4xx_hal.h\"
)
~~~

Another family still needs its own peripheral configuration and build verification. All examples using a built-in font assume that font is enabled.

## SPI and wiring

Initialize the peripheral and CS GPIO before calling `MAX7219_Init()`.

| SPI setting | Configuration |
| --- | --- |
| Mode | Master |
| Direction | Transmit-capable: one-line transmit or two-line SPI |
| Word size | 8-bit or 16-bit |
| Bit order | MSB first |
| NSS | Software |
| Clock sampling | SPI mode 0 or mode 3 |
| TI mode | Disabled |
| Clock frequency | At most 10 MHz |
| CS/LOAD | GPIO output, initially high |

For mode 0, use `SPI_POLARITY_LOW` and `SPI_PHASE_1EDGE`. For mode 3, use `SPI_POLARITY_HIGH` and `SPI_PHASE_2EDGE`.

The driver detects the word size from `spi->Init.DataSize`. It does not configure SPI, choose a prescaler, or enable GPIO clocks.

The MAX7219 samples DIN on rising clock edges and latches commands when LOAD rises. The 10 MHz limit and signal timing come from the [Analog Devices MAX7219/MAX7221 datasheet](https://www.analog.com/media/en/technical-documentation/data-sheets/MAX7219-MAX7221.pdf).

| STM32 signal | Display connection |
| --- | --- |
| MOSI | DIN of the first module |
| SCK | CLK of all modules in the chain |
| Configured CS GPIO | LOAD/CS of all modules in the chain |
| Ground | Common ground |
| No receive connection required | Last module's DOUT may remain unused |

Connect each module's DOUT to the next module's DIN:

~~~text
MOSI ──> DIN [nearest module] DOUT ──> DIN [next module] DOUT ──> ...
SCK  ─────── CLK ──────────────────────── CLK ────────────────── ...
CS   ─────── LOAD ─────────────────────── LOAD ───────────────── ...
~~~

Supply the module according to its schematic and electrical requirements. Consult the datasheet for supply, current, and logic-level compatibility.

One display chain uses one CS pin and one handle. Separate chains can share MOSI/SCK while using separate CS pins.

## Quick start

This is an alternative minimal application, not additional code to paste
alongside the existing demo. It uses four modules on SPI1 and the current
board's CS definitions and mounting orientation. Replace those settings for
other wiring.

~~~c
#include "main.h"
#include "MAX7219.h"

extern SPI_HandleTypeDef hspi1;

static MAX7219_HandleTypeDef display = {0};

static const MAX7219_Config display_config = {
    .spi = &hspi1,
    .cs_port = CS_GPIO_Port,
    .cs_pin = CS_Pin,
    .module_count = 4,
    .orientation = MAX7219_ROTATE_180,
    .reverse_chain = false,
    .brightness = 1,
    .timeout_ms = 10
};

/* Simple example policy; see Errors and recovery for retry handling. */
static void RequireOk(HAL_StatusTypeDef status)
{
    if (status != HAL_OK) {
        Error_Handler();
    }
}

void Display_Init(void)
{
    /* Call after HAL, system clock, GPIO, and SPI initialization. */
    RequireOk(MAX7219_Init(&display, &display_config));
    RequireOk(MAX7219_SetFont(&display, &MAX7219_Font5x7));

    MAX7219_DrawString(&display, 0, 0, "TEST");
    RequireOk(MAX7219_Update(&display));
}
~~~

For a single matrix, set `module_count = 1` and draw a character or bitmap instead of a long string.

For a minimal application, call `Display_Init()` after configuring peripherals
instead of running the full main demo. Later reference snippets assume this
`display` handle and the documentation-only `RequireOk()` helper; neither
is a global provided by the current main.c. Do not combine both examples on
the same physical chain. Place snippet statements inside application functions
unless specified otherwise.

## Configuration

`MAX7219_Init(dev, config)` copies the configuration. Later edits to the original config do not affect the initialized handle.

| Field | Type | Meaning |
| --- | --- | --- |
| `spi` | `SPI_HandleTypeDef *` | Initialized SPI object; must remain alive |
| `cs_port` | `GPIO_TypeDef *` | CS GPIO port |
| `cs_pin` | `uint16_t` | Exactly one GPIO pin bit |
| `module_count` | `uint8_t` | Actual chip count, 1 through the build-time capacity |
| `orientation` | `uint8_t` | Initial orientation of every module |
| `reverse_chain` | `bool` | Reverse logical module order relative to electrical order |
| `brightness` | `uint8_t` | Initial intensity, 0 through 15 |
| `timeout_ms` | `uint32_t` | Per-transaction timeout; zero selects 10 ms |

Zero-initialize handles and keep them alive throughout use. A `static` handle is convenient. The configuration may be temporary because it is copied, but its SPI object must remain valid.

Initialization configures every chip: shutdown, display test off, digit decoding off, all eight rows enabled, requested brightness, cleared display RAM, then normal operation.

It also clears the software framebuffer, selects `MAX7219_REPLACE` blending, and leaves **no font selected**. Reinitializing resets these settings and replaces per-module orientation and brightness overrides.

## Multiple displays

Create one handle per independently controlled display. There is no global current display.

### Separate SPI peripherals

This example assumes an MCU with three available, initialized SPI peripherals. Substitute the peripherals and CS pins your board actually has. The library does not create extra hardware SPI ports.

These counts require `MAX7219_MAX_MODULES >= 8`. Each SPI object must be
defined by your application, not merely declared `extern`. For a board with
only SPI1 available, use the independent shared-SPI example below.

~~~c
extern SPI_HandleTypeDef hspi1;
extern SPI_HandleTypeDef hspi2;
extern SPI_HandleTypeDef hspi3;

static MAX7219_HandleTypeDef panels[3] = {0};

static MAX7219_Config panel_configs[3] = {
    {
        .spi = &hspi1, .cs_port = GPIOA, .cs_pin = GPIO_PIN_4,
        .module_count = 1, .brightness = 1
    },
    {
        .spi = &hspi2, .cs_port = GPIOB, .cs_pin = GPIO_PIN_12,
        .module_count = 4, .brightness = 2
    },
    {
        .spi = &hspi3, .cs_port = GPIOC, .cs_pin = GPIO_PIN_0,
        .module_count = 8, .brightness = 3
    }
};

void Panels_Init(void)
{
    for (unsigned i = 0; i < 3; ++i) {
        RequireOk(MAX7219_Init(&panels[i], &panel_configs[i]));
        RequireOk(MAX7219_SetFont(&panels[i], &MAX7219_Font5x7));
    }

    MAX7219_DrawChar(&panels[0], 1, 0, 'A');
    MAX7219_DrawString(&panels[1], 0, 0, "LEFT");
    MAX7219_DrawString(&panels[2], 0, 0, "READY");

    for (unsigned i = 0; i < 3; ++i) {
        RequireOk(MAX7219_Update(&panels[i]));
    }
}
~~~

### Shared SPI peripheral

This is an alternative to the separate-SPI example. It only references
`hspi1`; no SPI2 or SPI3 declarations or definitions are needed.

The example uses the current PA4/CS pin plus PA3 and PA2 for two extra chains.
Configure all three CS pins as outputs initially high before calling it, and
substitute pins that are available and connected on your board. It requires
`MAX7219_MAX_MODULES >= 8` and uses `RequireOk()` from the quick start.

~~~c
extern SPI_HandleTypeDef hspi1;

static MAX7219_HandleTypeDef shared_panels[3] = {0};
static const MAX7219_Config shared_configs[3] = {
    {
        .spi = &hspi1, .cs_port = CS_GPIO_Port, .cs_pin = CS_Pin,
        .module_count = 1, .orientation = MAX7219_ROTATE_180, .brightness = 1
    },
    {
        .spi = &hspi1, .cs_port = GPIOA, .cs_pin = GPIO_PIN_3,
        .module_count = 4, .orientation = MAX7219_ROTATE_180, .brightness = 1
    },
    {
        .spi = &hspi1, .cs_port = GPIOA, .cs_pin = GPIO_PIN_2,
        .module_count = 8, .orientation = MAX7219_ROTATE_180, .brightness = 1
    }
};

void SharedPanels_Init(void)
{
    for (unsigned i = 0; i < 3; ++i) {
        RequireOk(MAX7219_Init(&shared_panels[i], &shared_configs[i]));
        RequireOk(MAX7219_SetFont(&shared_panels[i], &MAX7219_Font5x7));
        MAX7219_DrawChar(&shared_panels[i], 1, 0, (char)('A' + i));
        RequireOk(MAX7219_Update(&shared_panels[i]));
    }
}
~~~

Connect MOSI/SCK to each chain's input, with one CS GPIO per chain. Keep the other CS pins high.

MAX7219 shifts incoming data even while LOAD is high. Each driver transaction
therefore sends the complete chain before latching it. If other device types
share the bus, they must tolerate clocks while deselected, and the application
must restore the required SPI settings before each MAX7219 operation.

The library has no locks. In a single-threaded application, call operations sequentially. In an RTOS, protect both the display state and its shared SPI bus. The bus lock must cover CS assertion, transmission, and CS release; HAL's internal transfer lock alone is insufficient.

Do not modify a framebuffer while its update runs or call the synchronous APIs from an ISR. Independent handles do not make simultaneous access to the same SPI peripheral safe.

## Coordinates and orientation

The logical display is always `module_count * 8` pixels wide and 8 pixels high. Modules are numbered from zero, left to right.

~~~text
       module 0       module 1       module 2       module 3
x:       0..7           8..15          16..23         24..31
y:       0..7           0..7            0..7           0..7

(0,0) = top-left
x increases right; y increases down
~~~

Drawing coordinates are signed 16-bit values. Off-screen portions are clipped. Rectangle width/height arguments are pixel counts, not endpoints.

`MAX7219_GetWidth()` returns the logical width. `MAX7219_GetHeight()` returns 8. Both return zero for a null or uninitialized handle.

### Chain order

| Configuration | Logical module 0 |
| --- | --- |
| `reverse_chain = false` | Nearest module: DIN connected directly to MCU MOSI |
| `reverse_chain = true` | Farthest module: at the other end of the electrical chain |

This setting reverses module order, not pixels within a module. Choose it according to which physical end receives MCU data.

### Rotation and mirrors

| Constant | Effect inside each 8×8 module |
| --- | --- |
| `MAX7219_ROTATE_0` | No rotation |
| `MAX7219_ROTATE_90` | 90° clockwise |
| `MAX7219_ROTATE_180` | 180° |
| `MAX7219_ROTATE_270` | 270° clockwise |
| `MAX7219_MIRROR_X` | Reverse the logical x coordinate |
| `MAX7219_MIRROR_Y` | Reverse the logical y coordinate |

Combine one rotation with optional mirror flags using bitwise OR. Mirroring happens **before** rotation.

`MAX7219_ROTATION_MASK` (`0x03U`) selects the rotation bits;
`MAX7219_MIRROR_MASK` (`0x0CU`) selects the mirror flags. Their union,
`MAX7219_ORIENTATION_MASK` (`0x0FU`), defines all accepted orientation bits.
Initialization and orientation setters reject values with other bits set.

~~~c
RequireOk(MAX7219_SetOrientation(&display, MAX7219_ROTATE_180));

/* Module 1 has a different mounting orientation. */
RequireOk(MAX7219_SetModuleOrientation(
    &display, 1, MAX7219_ROTATE_90 | MAX7219_MIRROR_X));

RequireOk(MAX7219_Update(&display));
~~~

These setters change RAM settings; the next update applies them. Rotation is per module: a four-module logical display remains 32×8 even with 90° rotation. It does not become an 8×32 panel.

## Drawing and updating

Row, column, and module drawing functions operate in logical framebuffer space.
Orientation is applied only during transmission: `SetModuleRow()` changes a
logical row even when that module is rotated 90 degrees; its row argument is
not a physical MAX7219 digit-register address.

Compose the frame before sending it:

~~~c
MAX7219_ClearBuffer(&display);
MAX7219_DrawRect(&display, 0, 0, 8, 8, true);
MAX7219_DrawLine(&display, 0, 0, 7, 7, true);
MAX7219_SetPixel(&display, 12, 3, true);
RequireOk(MAX7219_Update(&display));
~~~

For pixel and shape functions, `state = true` sets pixels on and `false` sets them off. These functions do not use text/bitmap blend modes.

| Function | Software framebuffer | SPI |
| --- | --- | --- |
| `MAX7219_ClearBuffer()` | Clears it | None |
| `MAX7219_Fill()` | Sets every pixel on or off | None |
| `MAX7219_Update()` | Leaves drawing buffer unchanged | Changed physical rows, or rows marked for retry |
| `MAX7219_Clear()` | Clears it | Calls `Update()` |
| `MAX7219_Refresh()` | Leaves it unchanged | Forces all eight physical rows |

`Clear()` may send nothing if the display is already synchronized and blank. `Refresh()` resends pixel RAM; it does not restore control registers after power loss or a partial transmission.

### Rows, columns, and direct access

~~~c
MAX7219_SetRow(&display, 0, 0xff);           /* Top row of EVERY module. */
MAX7219_SetModuleRow(&display, 1, 7, 0x81); /* Ends of module 1's bottom row. */
MAX7219_SetColumn(&display, 9, 0x81);      /* Top/bottom of global column 9. */
RequireOk(MAX7219_Update(&display));
~~~

For a row byte, bit 7 is leftmost. For a column byte, bit 0 is topmost.

The public buffer is module-major: `buffer[module * 8 + row]`, eight consecutive row bytes per module. Direct edits are detected by the next update:

~~~c
display.buffer[0 * 8 + 2] |= 0x80; /* Module 0, row 2, leftmost pixel. */
RequireOk(MAX7219_Update(&display));
~~~

Keep indexes within the active module range. Other handle fields prefixed with `_` are internal and must not be changed.

### Shifting an image

~~~c
MAX7219_ShiftLeft(&display);
RequireOk(MAX7219_Update(&display));
~~~

Each shift moves the current logical image by one pixel and clears the vacated edge. Left/right shifts carry pixels across module boundaries. Up/down shifts operate within the eight-pixel display height. Shifts do not wrap pixels or transmit automatically.

## Bitmaps and blending

Bitmaps use **row-major, MSB-first** storage. Each row occupies `(width + 7) / 8` bytes. The next row starts at a new byte; unused bits at the end of a row are padding.

~~~c
static const uint8_t smile[8] = {
    0x3c, 0x42, 0xa5, 0x81,
    0xa5, 0x99, 0x42, 0x3c
};

MAX7219_ClearBuffer(&display);
MAX7219_DrawBitmap(&display, 0, 0, 8, 8, smile);
RequireOk(MAX7219_Update(&display));
~~~

A 10×2 bitmap needs four bytes:

~~~c
static const uint8_t wide_bitmap[4] = {
    0xff, 0xc0, /* Ten lit pixels; six padding bits. */
    0x80, 0x40  /* Leftmost and rightmost pixels lit. */
};

MAX7219_DrawBitmap(&display, 0, 3, 10, 2, wide_bitmap);
RequireOk(MAX7219_Update(&display));
~~~

The caller must supply enough readable bytes for the declared dimensions, even when drawing is clipped. The source must not overlap the display framebuffer. The API has no source-length argument.

| Blend mode | Source off | Source on |
| --- | --- | --- |
| `MAX7219_REPLACE` | Clear destination | Set destination |
| `MAX7219_OR` | Keep destination | Set destination |
| `MAX7219_XOR` | Keep destination | Toggle destination |

~~~c
RequireOk(MAX7219_SetBlendMode(&display, MAX7219_OR));
MAX7219_DrawBitmap(&display, 0, 0, 8, 8, smile);
RequireOk(MAX7219_Update(&display));
RequireOk(MAX7219_SetBlendMode(&display, MAX7219_REPLACE));
~~~

Blending affects bitmaps and text only. It persists until changed or reinitialized; the default is `MAX7219_REPLACE`.

## Fonts and text

Select a font after initialization:

~~~c
RequireOk(MAX7219_SetFont(&display, &MAX7219_Font5x7));
MAX7219_ClearBuffer(&display);
MAX7219_DrawString(&display, 0, 0, "HELLO");
RequireOk(MAX7219_Update(&display));
~~~

| Descriptor | Cell | Coverage | Glyph bytes |
| --- | --- | --- | --- |
| `MAX7219_Font3x5` | 3×5 | ASCII 32–126; lowercase uses uppercase shapes | 285 |
| `MAX7219_Font5x7` | 5×7 | ASCII 32–126, including distinct lowercase | 475 |

Both built-ins have fixed-width cells and one-pixel spacing. Pass a descriptor address such as `&MAX7219_Font5x7`, not the raw `font_5x7` data array.

`DrawChar()` paints one glyph cell. `DrawString()` also paints inter-character spacing in replace mode. Neither erases trailing space after the last character. Clear the previous text area before replacing a string with a shorter one.

Text is a single line of ASCII bytes. There is no newline layout, automatic wrapping, or UTF-8 decoding. Unsupported bytes use `?` if present in the selected font; otherwise they draw no glyph. Inter-character spacing still applies between bytes.

Font descriptors and their arrays must remain alive and unchanged while selected. `MAX7219_SetFont(&display, NULL)` disables text.

### Measuring and centering

`GetCharWidth()` excludes spacing. `GetStringWidth()` includes inter-character spacing, excludes trailing spacing, and saturates at `UINT16_MAX`.

This example centers text that fits and left-aligns longer text:

~~~c
const char *text = "TEST";
uint16_t text_width = MAX7219_GetStringWidth(&display, text);
uint16_t display_width = MAX7219_GetWidth(&display);
int16_t x = text_width <= display_width
    ? (int16_t)((display_width - text_width) / 2U)
    : 0;

MAX7219_ClearBuffer(&display);
MAX7219_DrawString(&display, x, 0, text);
RequireOk(MAX7219_Update(&display));
~~~

### Custom fonts

Font glyphs use **column-major** storage, unlike bitmaps. Each column occupies one byte, with bit 0 at the top.

| Field | Meaning |
| --- | --- |
| `data` | Glyph columns, ordered by character code |
| `widths` | Optional per-character cell widths; NULL for fixed width |
| `first`, `last` | Inclusive byte-code range |
| `width` | Fixed storage stride per glyph, 1–255 columns |
| `height` | Visible height, 1–8 pixels |
| `spacing` | Pixels between characters |

A custom font containing only `A`:

~~~c
static const uint8_t custom_a_data[] = {0x1e, 0x05, 0x1e};

static const MAX7219_Font custom_a_font = {
    .data = custom_a_data,
    .widths = NULL,
    .first = 'A',
    .last = 'A',
    .width = 3,
    .height = 5,
    .spacing = 1
};

/* Inside an application function: */
RequireOk(MAX7219_SetFont(&display, &custom_a_font));
MAX7219_ClearBuffer(&display);
MAX7219_DrawChar(&display, 0, 0, 'A');
RequireOk(MAX7219_Update(&display));
~~~

For proportional text, provide a `widths` entry for every character in the range. Each entry must be 1 through `font.width`.

Every glyph still reserves `font.width` data bytes. A narrower glyph uses the first columns of its slot; pad the rest. Required storage is:

~~~text
glyph_count = last - first + 1
data_bytes  = glyph_count * width
width_bytes = glyph_count          (when widths is supplied)
~~~

`SetFont()` validates descriptor values and width entries. It cannot validate the allocated length or lifetime of your arrays.

## Scrolling

Use buffer shifts for an existing image or the scrolling scheduler for text. Create one animation state per independently scrolling display.

File-scope declarations:

~~~c
static MAX7219_ScrollTypeDef marquee = {0};
static const char message[] = "HELLO FROM STM32";
~~~

These declarations can instead be `static` locals in `main()`, as in the
supplied demo. Keep the scrolling state and message alive for the animation.

Start after initializing the display and selecting a font:

~~~c
RequireOk(MAX7219_SetFont(&display, &MAX7219_Font5x7));
RequireOk(MAX7219_SetBlendMode(&display, MAX7219_REPLACE));
RequireOk(MAX7219_ScrollStart(
    &marquee, &display, message,
    0,             /* Text y position. */
    75,            /* Milliseconds per one-pixel step. */
    true,          /* Repeat after text exits. */
    HAL_GetTick()
));
~~~

Call regularly from the application loop:

~~~c
HAL_StatusTypeDef status = MAX7219_ScrollStep(&marquee, HAL_GetTick());

if (status != HAL_OK && status != HAL_BUSY) {
    Error_Handler(); /* Replace with the application's recovery policy. */
}

/* Run other application work here. */
~~~

`ScrollStart()` schedules the animation without transmitting. The first step is immediately due and draws a blank frame with the text just beyond the right edge. Each successful step moves left by one pixel.

A due `ScrollStep()` clears the framebuffer, draws the text, and calls `Update()`. It sends at most one frame per call; missed intervals are not replayed. `HAL_OK` may also mean no frame was due or the animation was inactive.

The scheduler uses no `HAL_Delay()`, but SPI remains synchronous: a due step occupies the caller until transmission completes or fails. Unsigned tick subtraction handles timer rollover when the scheduler is serviced regularly.

- The interval must be greater than zero.
- Measured text width must be 1–32767 pixels.
- The message must stay alive and unchanged throughout scrolling.
- `ScrollStart()` captures the selected font pointer and blend mode. Later
  `SetFont()` (including `NULL`) and `SetBlendMode()` calls affect ordinary
  drawing and future animations, but do not change the running animation.
- The captured font descriptor and its data/width arrays must stay alive and
  unchanged until the animation stops. Capturing a pointer does not copy them.
- `ScrollStep()` uses its captured settings without changing the display's
  currently selected font or blend mode, including when a transfer fails.
- The animation owns the whole framebuffer; its next due step replaces other drawings.
- Use a separate scrolling state and step call for each display.
- `HAL_BUSY` preserves position and scheduling time for retry; the framebuffer may already contain the pending frame.
- A non-repeating animation finishes blank and sets `marquee.active` to false.

Stop while keeping the current image visible:

~~~c
MAX7219_ScrollStop(&marquee);
~~~

Follow with `MAX7219_Clear()` if you also want to blank the display.

Each scrolling state stores one additional font pointer and one blend-mode
value. There is no font-data copy or additional framebuffer. Rebuild all code
using `MAX7219_ScrollTypeDef` when updating from the earlier structure layout.

## Brightness and power

These controls transmit immediately rather than waiting for `Update()`:

~~~c
RequireOk(MAX7219_SetBrightness(&display, 4));          /* All modules. */
RequireOk(MAX7219_SetModuleBrightness(&display, 1, 2)); /* Module 1. */

RequireOk(MAX7219_Shutdown(&display));
/* Software framebuffer and chip display RAM are retained. */
RequireOk(MAX7219_Wakeup(&display));
~~~

Brightness is 0–15. Zero is minimum intensity, not off. Values above 15 return `HAL_ERROR` rather than being clamped.

`Wakeup()` only changes the shutdown register. Call `Update()` if the software image changed while shut down. You can also update the chip while shut down, then wake it.

`SetDisplayTest(dev, true)` enables the chip's all-LED test. It overrides normal brightness/shutdown behavior; use briefly for diagnostics and disable afterward. The software image remains unchanged.

## Errors and recovery

Check functions returning `HAL_StatusTypeDef`.

| Status | Meaning and action |
| --- | --- |
| `HAL_OK` | Success; an update may have needed no SPI writes |
| `HAL_BUSY` | Bus unavailable; serialize access and retry |
| `HAL_TIMEOUT` | Transfer timed out; recover the bus and reinitialize the display |
| `HAL_ERROR` | Invalid arguments, unusable handle, or HAL transmission error; identify the cause |

Invalid arguments can return `HAL_ERROR` without any transmission. A HAL transmission error or timeout invalidates the handle: releasing CS after a partial transfer may latch an unintended register command, which pixel refresh alone cannot repair.

After a failed `Init()`, including `HAL_BUSY`, retry **initialization**, not `Update()`.

For an initialized display, a busy transfer leaves the handle usable and marks every row for retransmission. Retrying `Update()` resynchronizes pixels. A failed brightness or power command must itself be retried; an update does not replay control commands.

After a transmission error, timeout, or display power cycle:

1. Stop animations using the handle.
2. Recover/reinitialize the HAL SPI peripheral as required by the application.
3. Call `MAX7219_Init()` with your saved configuration.
4. Reapply font, blend, and any per-module overrides.
5. Redraw the frame or restart scrolling.

Once the bus is recovered, the display portion is:

~~~c
MAX7219_ScrollStop(&marquee);
RequireOk(MAX7219_Init(&display, &display_config));
RequireOk(MAX7219_SetFont(&display, &MAX7219_Font5x7));
MAX7219_DrawString(&display, 0, 0, "READY");
RequireOk(MAX7219_Update(&display));
~~~

Reinitialization clears the old image. This transmit-only driver cannot detect an unannounced display power loss.

## Memory and performance

Each handle allocates arrays according to the build-time capacity, even when its actual chain is shorter.

For `N = MAX7219_MAX_MODULES`:

| Storage | Bytes |
| --- | --- |
| Drawing framebuffer | `8 * N` |
| Last transmitted frame | `8 * N` |
| Per-module orientation | `N` |
| Configuration/bookkeeping | Additional fixed fields and compiler padding |

The arrays total `17 * N` bytes. Use `sizeof(MAX7219_HandleTypeDef)` for the complete target-specific size.

An update also uses `10 * N` bytes of stack arrays for the transformed frame and SPI packet, plus local variables and called-function stack usage. Fonts are shared constants rather than duplicated per display.

Choose a capacity large enough for your largest chain, and disable unneeded fonts to save flash.

### Transfer cost

- An unchanged, synchronized image skips packet assembly and requires zero SPI transactions.
- One changed physical row requires one complete-chain transaction.
- A full frame requires at most eight transactions.
- A transaction carries two bytes per module under one CS pulse.
- Modules unchanged for that row receive a NO-OP command.

For `N` active modules and `R` transmitted rows, the payload is `2 * N * R` bytes. Four modules with all rows changed use 64 bytes, or 512 wire bits, excluding software overhead.

The timeout applies separately to each transaction, not to an entire frame. Initialization also sends control registers. Compose multiple drawings before calling `Update()` to avoid sending intermediate images.

## Double buffering

There is one drawable framebuffer. Synchronous `Update()` completes before the application draws the next frame, provided the application follows the ownership rules.

The saved transmitted frame is a change-detection cache, not a drawable back buffer. True front/back buffers become useful when rendering and transmission overlap, such as a DMA API with explicit buffer ownership.

The MAX7219 latches individual registers rather than an entire software frame. Swapping software buffers would not make all eight hardware row updates atomic. This API has no double-buffer enable/disable function and does not promise tear-free frame replacement.

## API reference

Module/row indexes are zero-based. `dev` points to an initialized handle except when calling `Init()`. Exact C prototypes are in [MAX7219.h](Core/Inc/MAX7219.h).

### Device and settings

| Function | Return | Behavior |
| --- | --- | --- |
| `MAX7219_Init(dev, config)` | HAL status | Initialize chain and reset handle |
| `MAX7219_Update(dev)` | HAL status | Send changed physical rows |
| `MAX7219_Refresh(dev)` | HAL status | Force all physical rows |
| `MAX7219_Clear(dev)` | HAL status | Clear buffer and update |
| `MAX7219_SetBrightness(dev, level)` | HAL status | Immediate intensity change on all modules |
| `MAX7219_SetModuleBrightness(dev, module, level)` | HAL status | Immediate intensity change on one module |
| `MAX7219_Shutdown(dev)` | HAL status | Shut down the chain |
| `MAX7219_Wakeup(dev)` | HAL status | Return to normal operation |
| `MAX7219_SetDisplayTest(dev, enabled)` | HAL status | Enable/disable chip display test |
| `MAX7219_SetOrientation(dev, orientation)` | HAL status | Set all module orientations for next update |
| `MAX7219_SetModuleOrientation(dev, module, orientation)` | HAL status | Set one orientation for next update |
| `MAX7219_GetWidth(dev)` | `uint16_t` | Logical width, or zero for unusable handle |
| `MAX7219_GetHeight(dev)` | `uint8_t` | Eight, or zero for unusable handle |
| `MAX7219_SetBlendMode(dev, mode)` | HAL status | Select text/bitmap blending |

### Drawing

These functions do not transmit.

| Function | Return | Behavior |
| --- | --- | --- |
| `MAX7219_ClearBuffer(dev)` | `void` | Clear all active pixels |
| `MAX7219_Fill(dev, state)` | `void` | Set all active pixels on/off |
| `MAX7219_Invert(dev)` | `void` | Toggle all active pixels |
| `MAX7219_SetPixel(dev, x, y, state)` | `void` | Set one pixel, clipped to bounds |
| `MAX7219_GetPixel(dev, x, y)` | `bool` | Read pixel; false outside display |
| `MAX7219_SetRow(dev, row, value)` | `void` | Repeat row byte across every module |
| `MAX7219_SetModuleRow(dev, module, row, value)` | `void` | Write one module row |
| `MAX7219_SetColumn(dev, x, value)` | `void` | Write global column, bit 0 at top |
| `MAX7219_DrawLine(dev, x0, y0, x1, y1, state)` | `void` | Clipped line with both endpoints |
| `MAX7219_DrawRect(dev, x, y, width, height, state)` | `void` | Rectangle outline |
| `MAX7219_FillRect(dev, x, y, width, height, state)` | `void` | Filled rectangle |
| `MAX7219_DrawCircle(dev, x, y, radius, state)` | `void` | Circle outline centered at x/y |
| `MAX7219_FillCircle(dev, x, y, radius, state)` | `void` | Filled circle centered at x/y |
| `MAX7219_DrawBitmap(dev, x, y, width, height, bitmap)` | `void` | Clipped row-major bitmap |

Zero-size rectangles draw nothing. A radius-zero circle draws its center. Drawing silently ignores a null/uninitialized handle; it does not return diagnostic status.

### Fonts and text

| Function | Return | Behavior |
| --- | --- | --- |
| `MAX7219_SetFont(dev, font)` | HAL status | Validate/select font; NULL disables text |
| `MAX7219_DrawChar(dev, x, y, c)` | `void` | Draw one clipped glyph |
| `MAX7219_DrawString(dev, x, y, text)` | `void` | Draw one null-terminated line |
| `MAX7219_GetCharWidth(dev, c)` | `uint8_t` | Glyph cell width without spacing |
| `MAX7219_GetStringWidth(dev, text)` | `uint16_t` | Text width without trailing space; saturates at 65535 |

No selected font or an unusable handle produces zero measured width. A null or empty string also has zero width.

### Shifts and animation

| Function | Return | Behavior |
| --- | --- | --- |
| `MAX7219_ShiftLeft(dev)` | `void` | Move image one pixel left in RAM |
| `MAX7219_ShiftRight(dev)` | `void` | Move image one pixel right in RAM |
| `MAX7219_ShiftUp(dev)` | `void` | Move image one pixel up in RAM |
| `MAX7219_ShiftDown(dev)` | `void` | Move image one pixel down in RAM |
| `MAX7219_ScrollStart(scroll, dev, text, y, interval_ms, repeat, now)` | HAL status | Validate/schedule scrolling |
| `MAX7219_ScrollStep(scroll, now)` | HAL status | Render/update one frame when due |
| `MAX7219_ScrollStop(scroll)` | `void` | Deactivate without clearing |

## Troubleshooting

| Symptom | Check |
| --- | --- |
| Drawing is invisible | Initialize the handle and call `Update()` after drawing |
| Pixels work but text is blank | Select a font after every initialization; check text position |
| Text is cut off | Measure it against display width; scroll longer strings |
| Old pixels remain after shorter text | Clear its previous area before redrawing |
| Characters are mirrored/rotated | Adjust module orientation using an asymmetric test pattern |
| Whole character groups are reversed | Adjust `reverse_chain` separately from orientation |
| Only some modules work | Check count, DOUT-to-DIN links, and shared CLK/LOAD wiring |
| Persistent `HAL_BUSY` | Check task/ISR ownership and shared-bus serialization |
| Immediate `HAL_ERROR` from Init | Check pointers, single CS pin bit, count, brightness, orientation, SPI size, and MSB-first setting |
| Blank after shutdown | Call `Wakeup()`; update if the software frame changed |
| All LEDs ignore brightness | Disable display-test mode |
| Display reset but old image is not resent | Reinitialize to restore registers, then redraw |
| Missing built-in font symbol | Compile `fonts.c` and enable that font consistently |
| Unexpected handle corruption | Match capacity definitions across the build; check buffer indexes and lifetimes |

## Scope and validation

Run the focused regression tests from the project root with Python 3 and a
native GCC compiler on `PATH` (or set `CC` to the compiler executable):

~~~sh
python tests/run.py
~~~

These tests cover captured scrolling settings, font changes including `NULL`,
ordinary drawing after selection changes, busy retries and timeout handling,
tick rollover, and every 8-bit orientation value. They use a HAL stub and do
not require a board. The runner builds in a temporary directory.

The implementation supports horizontal chains with an eight-pixel logical height, per-module orientation, independent handles, and synchronous HAL SPI. It does not implement stacked two-dimensional panel layouts, seven-segment decoding, DMA/asynchronous output, Unicode layout, or hardware frame swapping.

Implementation validation covered STM32F103x6 ARM compilation with strict warnings, C++ header compilation, host-side static analysis, and simulated-driver tests at capacities of 1, 8, and 32 modules. Simulation exercised separate/shared SPI buses, 8-/16-bit transfers, chain order, orientation, drawing, fonts, scrolling, and failure handling.

The complete main demo also builds and links for the project's STM32F103C6 target. It has not been flashed or verified on physical hardware here. Integration still requires checking the board's SPI setup, wiring, module orientation, and electrical requirements.

## Sponsorship and license

Support maintenance through [GitHub Sponsors](https://github.com/sponsors/AndiArvy). The driver uses the [MIT license](LICENSE). See the [third-party notices](THIRD_PARTY_NOTICES.md) for bundled STM32Cube components.

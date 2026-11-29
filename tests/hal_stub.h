#ifndef MAX7219_TEST_HAL_H
#define MAX7219_TEST_HAL_H
#include <stdint.h>
#define SPI_DATASIZE_8BIT 0U
#define SPI_DATASIZE_16BIT 2048U
#define SPI_FIRSTBIT_MSB 0U
typedef enum { HAL_OK, HAL_ERROR, HAL_BUSY, HAL_TIMEOUT } HAL_StatusTypeDef;
typedef struct { uint32_t DataSize, FirstBit; } SPI_InitTypeDef;
typedef struct { SPI_InitTypeDef Init; } SPI_HandleTypeDef;
typedef struct { unsigned id; } GPIO_TypeDef;
typedef enum { GPIO_PIN_RESET, GPIO_PIN_SET } GPIO_PinState;
void HAL_GPIO_WritePin(GPIO_TypeDef *, uint16_t, GPIO_PinState);
HAL_StatusTypeDef HAL_SPI_Transmit(SPI_HandleTypeDef *, uint8_t *, uint16_t, uint32_t);
#endif

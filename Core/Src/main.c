/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "MAX7219.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
SPI_HandleTypeDef hspi1;

/* USER CODE BEGIN PV */

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_SPI1_Init(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */


/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */
  /* All demo data and settings live here. Change module_count for your chain. */
  static MAX7219_HandleTypeDef display = {0};
  static MAX7219_ScrollTypeDef scroll = {0};

  const MAX7219_Config config = {
    .spi = &hspi1,
    .cs_port = CS_GPIO_Port,
    .cs_pin = CS_Pin,
    .module_count = 4,
    .orientation = MAX7219_ROTATE_180,
    .reverse_chain = false,
    .brightness = 1,
    .timeout_ms = 10
  };

  const uint8_t max_brightness = 4;
  const bool run_display_test = false; /* Optional all-LED hardware test. */

  static const uint8_t smile[8] = {
    0x3c, 0x42, 0xa5, 0x81, 0xa5, 0x99, 0x42, 0x3c
  };
  static const uint8_t heart[8] = {
    0x00, 0x66, 0xff, 0xff, 0x7e, 0x3c, 0x18, 0x00
  };
  static const uint8_t arrow[8] = {
    0x08, 0x0c, 0xfe, 0xff, 0xfe, 0x0c, 0x08, 0x00
  };

  /* Custom font: column bytes for digits 0..3, with a narrower '1'. */
  static const uint8_t number_data[] = {
    0x1f, 0x11, 0x1f, 0x1f, 0x00, 0x00,
    0x1d, 0x15, 0x17, 0x15, 0x15, 0x1f
  };
  static const uint8_t number_widths[] = {3, 1, 3, 3};
  static const MAX7219_Font number_font = {
    .data = number_data,
    .widths = number_widths,
    .first = '0', .last = '3',
    .width = 3, .height = 5, .spacing = 1
  };
  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_SPI1_Init();
  /* USER CODE BEGIN 2 */
  MAX7219_Init(&display, &config);

  uint16_t width = MAX7219_GetWidth(&display);
  uint8_t height = MAX7219_GetHeight(&display);
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* 1. Center text using the 5x7 font. */
    MAX7219_SetFont(&display, &MAX7219_Font5x7);
    MAX7219_ClearBuffer(&display);
    uint16_t text_width = MAX7219_GetStringWidth(&display, "ANDI");
    int16_t text_x = text_width <= width ? (int16_t)((width - text_width) / 2U) : 0;
    MAX7219_DrawString(&display, text_x, 0, "ANDI");
    MAX7219_Refresh(&display);
    HAL_Delay(1500);

    /* 2. Try the smaller font, then the custom proportional font. */
    MAX7219_SetFont(&display, &MAX7219_Font3x5);
    MAX7219_ClearBuffer(&display);
    MAX7219_DrawString(&display, 0, 1, "3X5 FONT");
    MAX7219_Update(&display);
    HAL_Delay(1500);

    MAX7219_SetFont(&display, &number_font);
    MAX7219_ClearBuffer(&display);
    MAX7219_DrawString(&display, 0, 1, "0123");
    MAX7219_Update(&display);
    HAL_Delay(1500);

    /* 3. Show the logical number of each module. */
    MAX7219_SetFont(&display, &MAX7219_Font5x7);
    MAX7219_ClearBuffer(&display);
    for (uint8_t m = 0; m < config.module_count; ++m)
    {
      char c = (char)('0' + m % 10U);
      uint8_t char_width = MAX7219_GetCharWidth(&display, c);
      MAX7219_DrawChar(&display, (int16_t)(8U * m + (8U - char_width) / 2U), 0, c);
    }
    MAX7219_Update(&display);
    HAL_Delay(1500);

    /* 4. Move a pixel across a dotted line. Graphics work without a font. */
    MAX7219_SetFont(&display, NULL);
    for (int16_t x = 0; x < (int16_t)width; ++x)
    {
      MAX7219_ClearBuffer(&display);
      MAX7219_SetRow(&display, 3, 0x55);
      MAX7219_SetPixel(&display, x, 3, !MAX7219_GetPixel(&display, x, 3));
      MAX7219_SetPixel(&display, x, 2, true);
      MAX7219_Update(&display);
      HAL_Delay(60);
    }

    /* 5. Scan rows, including a separate marker on each module. */
    for (uint8_t row = 0; row < height; ++row)
    {
      MAX7219_ClearBuffer(&display);
      MAX7219_SetRow(&display, row, 0xff);
      for (uint8_t m = 0; m < config.module_count; ++m)
      {
        MAX7219_SetModuleRow(&display, m, (uint8_t)((row + 1U) % height),
                             (uint8_t)(0x80U >> (m % 8U)));
      }
      MAX7219_Update(&display);
      HAL_Delay(180);
    }

    /* 6. Scan columns across the whole chain. */
    for (int16_t x = 0; x < (int16_t)width; ++x)
    {
      MAX7219_ClearBuffer(&display);
      MAX7219_SetColumn(&display, x, 0xff);
      MAX7219_Update(&display);
      HAL_Delay(60);
    }

    /* 7. Rectangles, a diagonal, filled areas, and circles. */
    MAX7219_ClearBuffer(&display);
    MAX7219_DrawRect(&display, 0, 0, width, height, true);
    MAX7219_DrawLine(&display, 0, 0, (int16_t)(width - 1U), 7, true);
    MAX7219_Update(&display);
    HAL_Delay(1000);

    MAX7219_ClearBuffer(&display);
    for (uint8_t m = 0; m < config.module_count; ++m)
    {
      MAX7219_FillRect(&display, (int16_t)(8U * m + 1U), 1, 6, 6, true);
      MAX7219_FillRect(&display, (int16_t)(8U * m + 3U), 3, 2, 2, false);
    }
    MAX7219_Update(&display);
    HAL_Delay(1000);

    MAX7219_ClearBuffer(&display);
    for (uint8_t m = 0; m < config.module_count; ++m)
    {
      MAX7219_DrawCircle(&display, (int16_t)(8U * m + 3U), 3, 3, true);
      MAX7219_FillCircle(&display, (int16_t)(8U * m + 3U), 3, 1, true);
    }
    MAX7219_Update(&display);
    HAL_Delay(1000);

    /* 8. Fill the display, then invert it. */
    MAX7219_Fill(&display, true);
    MAX7219_Update(&display);
    HAL_Delay(300);
    MAX7219_Invert(&display);
    MAX7219_Update(&display);
    HAL_Delay(300);

    /* 9. Draw a bitmap on each module. */
    MAX7219_ClearBuffer(&display);
    for (uint8_t m = 0; m < config.module_count; ++m)
    {
      MAX7219_DrawBitmap(&display, (int16_t)(8U * m), 0, 8, 8, smile);
    }
    MAX7219_Update(&display);
    HAL_Delay(1000);

    /* 10. Compare replace, OR, and XOR over a checkerboard. */
    const MAX7219_BlendMode modes[] = {MAX7219_REPLACE, MAX7219_OR, MAX7219_XOR};
    for (unsigned mode = 0; mode < 3; ++mode)
    {
      for (uint8_t row = 0; row < height; ++row)
      {
        MAX7219_SetRow(&display, row, row % 2U == 0U ? 0x55 : 0xaa);
      }
      MAX7219_SetBlendMode(&display, modes[mode]);
      for (uint8_t m = 0; m < config.module_count; ++m)
      {
        MAX7219_DrawBitmap(&display, (int16_t)(8U * m), 0, 8, 8, heart);
      }
      MAX7219_Update(&display);
      HAL_Delay(1000);
    }
    MAX7219_SetBlendMode(&display, MAX7219_REPLACE);

    /* 11. Shift left, right, up, and down. Redraw before each direction. */
    MAX7219_ClearBuffer(&display);
    MAX7219_DrawBitmap(&display, (int16_t)((width - 8U) / 2U), 0, 8, 8, smile);
    for (unsigned i = 0; i < 8; ++i)
    {
      MAX7219_ShiftLeft(&display);
      MAX7219_Update(&display);
      HAL_Delay(120);
    }

    MAX7219_ClearBuffer(&display);
    MAX7219_DrawBitmap(&display, (int16_t)((width - 8U) / 2U), 0, 8, 8, smile);
    for (unsigned i = 0; i < 8; ++i)
    {
      MAX7219_ShiftRight(&display);
      MAX7219_Update(&display);
      HAL_Delay(120);
    }

    MAX7219_ClearBuffer(&display);
    MAX7219_DrawBitmap(&display, (int16_t)((width - 8U) / 2U), 0, 8, 8, smile);
    for (unsigned i = 0; i < 8; ++i)
    {
      MAX7219_ShiftUp(&display);
      MAX7219_Update(&display);
      HAL_Delay(120);
    }

    MAX7219_ClearBuffer(&display);
    MAX7219_DrawBitmap(&display, (int16_t)((width - 8U) / 2U), 0, 8, 8, smile);
    for (unsigned i = 0; i < 8; ++i)
    {
      MAX7219_ShiftDown(&display);
      MAX7219_Update(&display);
      HAL_Delay(120);
    }

    /* 12. Rotate the arrow on each module independently. */
    for (uint8_t rotation = 0; rotation < 4; ++rotation)
    {
      MAX7219_ClearBuffer(&display);
      for (uint8_t m = 0; m < config.module_count; ++m)
      {
        uint8_t orientation = (uint8_t)(((unsigned)config.orientation + rotation + m) & MAX7219_ROTATION_MASK);
        orientation |= (uint8_t)(config.orientation & MAX7219_MIRROR_MASK);
        MAX7219_SetModuleOrientation(&display, m, orientation);
        MAX7219_DrawBitmap(&display, (int16_t)(8U * m), 0, 8, 8, arrow);
      }
      MAX7219_Update(&display);
      HAL_Delay(700);
    }

    /* 13. Mirror all modules, then restore the configured mounting. */
    const uint8_t mirrors[] = {
      0, MAX7219_MIRROR_X, MAX7219_MIRROR_Y,
      MAX7219_MIRROR_X | MAX7219_MIRROR_Y
    };
    for (unsigned i = 0; i < 4; ++i)
    {
      MAX7219_SetOrientation(&display, (uint8_t)(config.orientation ^ mirrors[i]));
      MAX7219_Update(&display);
      HAL_Delay(700);
    }
    MAX7219_SetOrientation(&display, config.orientation);
    MAX7219_Update(&display);

    /* 14. Fade the chain, then give each module a different brightness. */
    for (uint8_t level = 0; level <= max_brightness; ++level)
    {
      MAX7219_SetBrightness(&display, level);
      HAL_Delay(200);
    }
    for (int level = max_brightness; level >= 0; --level)
    {
      MAX7219_SetBrightness(&display, (uint8_t)level);
      HAL_Delay(200);
    }
    for (uint8_t m = 0; m < config.module_count; ++m)
    {
      MAX7219_SetModuleBrightness(&display, m, (uint8_t)(m % (max_brightness + 1U)));
    }
    HAL_Delay(1000);
    MAX7219_SetBrightness(&display, config.brightness);

    /* 15. Shutdown retains the image; wakeup shows it again. */
    MAX7219_Shutdown(&display);
    HAL_Delay(500);
    MAX7219_Wakeup(&display);
    HAL_Delay(500);

    /* Optional test mode overrides brightness. Leave disabled for normal demos. */
    if (run_display_test)
    {
      MAX7219_SetDisplayTest(&display, true);
      HAL_Delay(100);
    }
    MAX7219_SetDisplayTest(&display, false);
    MAX7219_Clear(&display);

    /* 16. Scrolling keeps the font captured by ScrollStart. */
    MAX7219_SetFont(&display, &MAX7219_Font5x7);
    MAX7219_ScrollStart(&scroll, &display, "ANDI - STM32 MAX7219 - HELLO WORLD!",
                        0, 45, false, HAL_GetTick());

    /* Select 3x5 for ordinary drawing and show a small A before scrolling. */
    MAX7219_SetFont(&display, &MAX7219_Font3x5);
    MAX7219_DrawChar(&display, 0, 1, 'A');
    MAX7219_Update(&display);
    HAL_Delay(1000);

    /* The message still scrolls in 5x7, despite the new font selection. */
    while (scroll.active)
    {
      MAX7219_ScrollStep(&scroll, HAL_GetTick());
      HAL_Delay(1);
    }
    MAX7219_ScrollStop(&scroll);

    /* Ordinary drawing still uses 3x5; no SetFont call is needed here. */
    MAX7219_ClearBuffer(&display);
    MAX7219_DrawChar(&display, 0, 1, 'A');
    MAX7219_Update(&display);
    HAL_Delay(1000);
    MAX7219_Clear(&display);
    HAL_Delay(1000);
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.HSEPredivValue = RCC_HSE_PREDIV_DIV1;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLMUL = RCC_PLL_MUL9;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief SPI1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_SPI1_Init(void)
{

  /* USER CODE BEGIN SPI1_Init 0 */

  /* USER CODE END SPI1_Init 0 */

  /* USER CODE BEGIN SPI1_Init 1 */

  /* USER CODE END SPI1_Init 1 */
  /* SPI1 parameter configuration*/
  hspi1.Instance = SPI1;
  hspi1.Init.Mode = SPI_MODE_MASTER;
  hspi1.Init.Direction = SPI_DIRECTION_1LINE;
  hspi1.Init.DataSize = SPI_DATASIZE_16BIT;
  hspi1.Init.CLKPolarity = SPI_POLARITY_LOW;
  hspi1.Init.CLKPhase = SPI_PHASE_1EDGE;
  hspi1.Init.NSS = SPI_NSS_SOFT;
  hspi1.Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_8;
  hspi1.Init.FirstBit = SPI_FIRSTBIT_MSB;
  hspi1.Init.TIMode = SPI_TIMODE_DISABLE;
  hspi1.Init.CRCCalculation = SPI_CRCCALCULATION_DISABLE;
  hspi1.Init.CRCPolynomial = 10;
  if (HAL_SPI_Init(&hspi1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN SPI1_Init 2 */

  /* USER CODE END SPI1_Init 2 */

}

/**
  * @brief GPIO Initialization Function
  * @param None
  * @retval None
  */
static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};
  /* USER CODE BEGIN MX_GPIO_Init_1 */

  /* USER CODE END MX_GPIO_Init_1 */

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOC_CLK_ENABLE();
  __HAL_RCC_GPIOD_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(CS_GPIO_Port, CS_Pin, GPIO_PIN_SET);

  /*Configure GPIO pin : CS_Pin */
  GPIO_InitStruct.Pin = CS_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(CS_GPIO_Port, &GPIO_InitStruct);

  /* USER CODE BEGIN MX_GPIO_Init_2 */

  /* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */

/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */

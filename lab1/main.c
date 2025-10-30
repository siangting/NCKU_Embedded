/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : FreeRTOS + Polling + Queue Example
  ******************************************************************************
  * @attention
  *  - 以 FreeRTOS Task 週期性輪詢按鈕，並使用軟體防抖來偵測「剛按下」事件。
  *  - 透過 Queue 將按鈕事件送給 LED_Task，切換兩種 LED 模式：
  *    S1: 紅->橙->綠 (各 1 秒)
  *    S2: 橙燈閃爍 (2 秒 ON / 2 秒 OFF)
  ******************************************************************************
  */
/* USER CODE END Header */

/* Includes ------------------------------------------------------------------*/
#include "main.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */
/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define BUTTON_POLL_PERIOD_MS  5U   // 按鈕輪詢週期
#define DEBOUNCE_DELAY_MS      5U   // 防抖延遲 (毫秒)
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */
/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
/* USER CODE BEGIN PV */

/**
  * @brief ledMode 表示當前 LED 狀態：
  *        0 = S1 (紅->橙->綠，各亮1秒)
  *        1 = S2 (橙燈閃爍，2秒亮/2秒滅)
  */
static volatile uint8_t ledMode = 0;

/**
  * @brief 佇列，用來在 Button_Task 和 LED_Task 間傳遞「按鈕被按下」事件
  */
static QueueHandle_t xButtonQueue = NULL;

/**
  * @brief 任務句柄 (可視需求使用)
  */
TaskHandle_t xHandle_Button = NULL;
TaskHandle_t xHandle_LED    = NULL;

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
/* USER CODE BEGIN PFP */
static void Button_Task(void *pvParameters);
static void LED_Task(void *pvParameters);
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/**
  * @brief Button_Task
  *        以 polling (輪詢) 方式偵測按鈕。
  *        若偵測到按鈕「剛按下」(由 0->1)，則再等 DEBOUNCE_DELAY_MS 做防抖，
  *        確認仍是按下狀態，便送一個訊息到 xButtonQueue。
  */
static void Button_Task(void *pvParameters)
{
  uint8_t prevState = 0;  // 前一次迴圈的按鈕狀態 (0: 沒按, 1: 按下)

  for (;;)
  {
    // 讀取按鈕 GPIO
    uint8_t currentState = (uint8_t)HAL_GPIO_ReadPin(BLUE_BUTTON_GPIO_Port, BLUE_BUTTON_Pin);

    // 檢查是否剛剛由 0 -> 1 (未按 -> 按下)
    if (currentState == 1 && prevState == 0)
    {
      // 軟體防抖：先延遲 10 ms
      vTaskDelay(pdMS_TO_TICKS(DEBOUNCE_DELAY_MS));

      // 再讀一次，確認是否依然按下
      if (HAL_GPIO_ReadPin(BLUE_BUTTON_GPIO_Port, BLUE_BUTTON_Pin) == GPIO_PIN_SET)
      {
        // 送訊息到佇列 (內容可隨意，這裡用 1 表示 "按鈕事件")
        uint8_t msg = 1;
        xQueueSend(xButtonQueue, &msg, 0);

        // 等待按鈕鬆開 (避免重複送多次)
        while (HAL_GPIO_ReadPin(BLUE_BUTTON_GPIO_Port, BLUE_BUTTON_Pin) == GPIO_PIN_SET)
        {
          vTaskDelay(pdMS_TO_TICKS(10));
        }
      }
    }

    prevState = currentState;

    // 每回合休息一下，降低 CPU 負擔
    vTaskDelay(pdMS_TO_TICKS(BUTTON_POLL_PERIOD_MS));
  }
}

/**
  * @brief LED_Task
  *        收到按鈕事件 (透過 Queue) 時，切換 ledMode (0<->1)，
  *        並依 ledMode 執行兩種模式：
  *          S1: 紅->橙->綠，各亮1秒
  *          S2: 橙燈閃爍 (2秒 ON, 2秒 OFF)
  */
static void LED_Task(void *pvParameters)
{
  // 先清除所有 LED
  HAL_GPIO_WritePin(GPIOD, GREEN_LED_Pin | ORANGE_LED_Pin | RED_LED_Pin | GPIO_PIN_15, GPIO_PIN_RESET);

  uint8_t recvMsg = 0;

  for (;;)
  {
    // 先檢查是否有新的按鈕訊號
    if (xQueueReceive(xButtonQueue, &recvMsg, 0) == pdPASS)
    {
      // 收到按鈕事件 -> 切換模式
      ledMode = !ledMode;
    }

    if (ledMode == 0)
    {
      /* S1: 紅->橙->綠 (各1秒) */

      // 紅燈 ON
      HAL_GPIO_WritePin(GPIOD, RED_LED_Pin, GPIO_PIN_SET);
      HAL_GPIO_WritePin(GPIOD, ORANGE_LED_Pin | GREEN_LED_Pin, GPIO_PIN_RESET);
      vTaskDelay(pdMS_TO_TICKS(1000));

      // 橙燈 ON
      HAL_GPIO_WritePin(GPIOD, ORANGE_LED_Pin, GPIO_PIN_SET);
      HAL_GPIO_WritePin(GPIOD, RED_LED_Pin | GREEN_LED_Pin, GPIO_PIN_RESET);
      vTaskDelay(pdMS_TO_TICKS(1000));

      // 綠燈 ON
      HAL_GPIO_WritePin(GPIOD, GREEN_LED_Pin, GPIO_PIN_SET);
      HAL_GPIO_WritePin(GPIOD, RED_LED_Pin | ORANGE_LED_Pin, GPIO_PIN_RESET);
      vTaskDelay(pdMS_TO_TICKS(1000));
    }
    else
    {
      /* S2: 橙燈閃爍 (2秒 ON, 2秒 OFF) */
      HAL_GPIO_WritePin(GPIOD, ORANGE_LED_Pin, GPIO_PIN_SET);
      HAL_GPIO_WritePin(GPIOD, RED_LED_Pin | GREEN_LED_Pin, GPIO_PIN_RESET);
      vTaskDelay(pdMS_TO_TICKS(2000));

      HAL_GPIO_WritePin(GPIOD, ORANGE_LED_Pin, GPIO_PIN_RESET);
      vTaskDelay(pdMS_TO_TICKS(2000));
    }
  }
}
/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{
  /* MCU Configuration--------------------------------------------------------*/
  HAL_Init();
  SystemClock_Config();
  MX_GPIO_Init();

  /* 建立 Queue 用於按鈕事件 */
  xButtonQueue = xQueueCreate(5, sizeof(uint8_t));
  if (xButtonQueue == NULL)
  {
    // 建立失敗
    Error_Handler();
  }

  /* 建立 Button_Task */
  BaseType_t xReturned = xTaskCreate(
      Button_Task,       /* 任務函式 */
      "Button_Task",     /* 任務名稱 */
      128,               /* Stack 大小 */
      NULL,              /* 傳入參數 */
      1,                 /* 優先順序 */
      &xHandle_Button    /* 任務句柄 (可不使用) */
  );
  if (xReturned != pdPASS)
  {
    Error_Handler();
  }

  /* 建立 LED_Task */
  xReturned = xTaskCreate(
      LED_Task,
      "LED_Task",
      128,
      NULL,
      1,
      &xHandle_LED
  );
  if (xReturned != pdPASS)
  {
    Error_Handler();
  }

  /* 啟動排程器 */
  vTaskStartScheduler();

  /* 理論上不會執行到這裡 */
  while (1)
  {
  }
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  // 與你的原程式相同，或使用 STM32CubeIDE 自動生成
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  __HAL_RCC_PWR_CLK_ENABLE();
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

  RCC_OscInitStruct.OscillatorType      = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState           = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue= RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState       = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource      = RCC_PLLSOURCE_HSI;
  RCC_OscInitStruct.PLL.PLLM           = 8;
  RCC_OscInitStruct.PLL.PLLN           = 50;
  RCC_OscInitStruct.PLL.PLLP           = RCC_PLLP_DIV4;
  RCC_OscInitStruct.PLL.PLLQ           = 7;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  RCC_ClkInitStruct.ClockType           = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK
                                        | RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource       = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider      = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider     = RCC_HCLK_DIV4;
  RCC_ClkInitStruct.APB2CLKDivider     = RCC_HCLK_DIV2;
  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_0) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief GPIO Initialization Function
  * @param None
  * @retval None
  *
  * 注意：按鈕要設為 GPIO_MODE_INPUT，而非中斷模式！
  * LED 腳位要設為 OUTPUT_PP。
  */
static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOD_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();
  // 如果還有其他 PORT 需要，也要開時鐘

  /* Configure GPIO pin Output Level (LED 全部先關閉) */
  HAL_GPIO_WritePin(GPIOD, GREEN_LED_Pin | ORANGE_LED_Pin | RED_LED_Pin | GPIO_PIN_15, GPIO_PIN_RESET);

  /*=== 配置 LED (PD12/13/14) 為輸出推挽 ===*/
  GPIO_InitStruct.Pin   = GREEN_LED_Pin | ORANGE_LED_Pin | RED_LED_Pin;
  GPIO_InitStruct.Mode  = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull  = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOD, &GPIO_InitStruct);

  /*=== 配置按鈕 (PA0) 為輸入模式 (非中斷) ===*/
  GPIO_InitStruct.Pin  = BLUE_BUTTON_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;  // <-- 這裡是關鍵：用輪詢
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(BLUE_BUTTON_GPIO_Port, &GPIO_InitStruct);
}

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  __disable_irq();
  while (1)
  {
    // 可以加個 LED 提示
  }
}

#ifdef USE_FULL_ASSERT
void assert_failed(uint8_t *file, uint32_t line)
{
}
#endif

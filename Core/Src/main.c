#include "main.h"
#include "adc.h"
#include "dma.h"
#include "gpio.h"

/* ── Буфер DMA: [0]=PA0 шлейф1, [1]=PA1 шлейф2 ── */
volatile uint16_t adc_buf[2];
volatile uint8_t  adc_ready = 0;

/* ── Пороги АЦП 12-бит, 3.3В, ворота ±390 ── */
#define ADC_BTN1_HI   390u
#define ADC_BTN2_LO  1000u
#define ADC_BTN2_HI  1780u
#define ADC_BTN3_LO  2353u
#define ADC_BTN3_HI  3131u

/* ── GPIOB светодиоды (активный HIGH) ── */
#define LED_CH1_BTN1  GPIO_PIN_0
#define LED_CH1_BTN2  GPIO_PIN_1
#define LED_CH1_BTN3  GPIO_PIN_10
#define LED_CH2_BTN1  GPIO_PIN_11
#define LED_CH2_BTN2  GPIO_PIN_12
#define LED_CH2_BTN3  GPIO_PIN_13
#define LEDS_ALL \
    (GPIO_PIN_0  | GPIO_PIN_1  | GPIO_PIN_10 | \
     GPIO_PIN_11 | GPIO_PIN_12 | GPIO_PIN_13)

/* ── PC13 встроенный LED (активный LOW) ── */
#define LED_BI_PIN   GPIO_PIN_13
#define LED_BI_PORT  GPIOC

/* ── Прототипы ── */
void SystemClock_Config(void);
static uint8_t classify_btn(uint16_t adc);
static void    apply_leds(uint8_t b1, uint8_t b2);

/* ════════════════════════════════════════════════ */
/* Колбэк — вызывается из stm32f1xx_it.c          */
/* ТОЛЬКО флаг, никакой логики внутри прерывания  */
/* ════════════════════════════════════════════════ */
void HAL_ADC_ConvCpltCallback(
    ADC_HandleTypeDef *hadc)
{
    if (hadc->Instance == ADC1)
        adc_ready = 1;
}

/* ════════════════════════════════════════════════ */
int main(void)
{
    HAL_Init();
    SystemClock_Config();

    /* Порядок строго: DMA до ADC */
    MX_GPIO_Init();
    MX_DMA_Init();
    MX_ADC1_Init();

    /* Калибровка до старта DMA */
    HAL_ADCEx_Calibration_Start(&hadc1);

    /* Единственный запуск — Circular крутит сам */
    HAL_ADC_Start_DMA(
        &hadc1,
        (uint32_t *)adc_buf,
        2
    );

    while (1)
    {
        if (adc_ready)
        {
            adc_ready = 0;

            /* Атомарно читаем буфер */
            uint16_t r0 = adc_buf[0];
            uint16_t r1 = adc_buf[1];

            apply_leds(
                classify_btn(r0),
                classify_btn(r1)
            );
        }

        HAL_Delay(20);
    }
}

/* ════════════════════════════════════════════════ */
static uint8_t classify_btn(uint16_t adc)
{
    if (adc <= ADC_BTN1_HI)
        return 1;

    if (adc >= ADC_BTN2_LO &&
        adc <= ADC_BTN2_HI)
        return 2;

    if (adc >= ADC_BTN3_LO &&
        adc <= ADC_BTN3_HI)
        return 3;

    return 0; /* покой */
}

/* ════════════════════════════════════════════════ */
static void apply_leds(uint8_t b1, uint8_t b2)
{
    /* Сброс всех */
    HAL_GPIO_WritePin(
        GPIOB, LEDS_ALL, GPIO_PIN_RESET);

    /* Шлейф 1 → PB0, PB1, PB10 */
    switch (b1)
    {
        case 1:
            HAL_GPIO_WritePin(
                GPIOB, LED_CH1_BTN1,
                GPIO_PIN_SET);
            break;
        case 2:
            HAL_GPIO_WritePin(
                GPIOB, LED_CH1_BTN2,
                GPIO_PIN_SET);
            break;
        case 3:
            HAL_GPIO_WritePin(
                GPIOB, LED_CH1_BTN3,
                GPIO_PIN_SET);
            break;
        default:
            break;
    }

    /* Шлейф 2 → PB11, PB12, PB13 */
    switch (b2)
    {
        case 1:
            HAL_GPIO_WritePin(
                GPIOB, LED_CH2_BTN1,
                GPIO_PIN_SET);
            break;
        case 2:
            HAL_GPIO_WritePin(
                GPIOB, LED_CH2_BTN2,
                GPIO_PIN_SET);
            break;
        case 3:
            HAL_GPIO_WritePin(
                GPIOB, LED_CH2_BTN3,
                GPIO_PIN_SET);
            break;
        default:
            break;
    }

    /* PC13 — любая кнопка нажата */
    if (b1 != 0 || b2 != 0)
        HAL_GPIO_WritePin(
            LED_BI_PORT, LED_BI_PIN,
            GPIO_PIN_RESET); /* LOW = вкл */
    else
        HAL_GPIO_WritePin(
            LED_BI_PORT, LED_BI_PIN,
            GPIO_PIN_SET);
}

/* ════════════════════════════════════════════════ */
void SystemClock_Config(void)
{
    RCC_OscInitTypeDef RCC_OscInitStruct = {0};
    RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};
    RCC_PeriphCLKInitTypeDef PeriphClkInit = {0};

    RCC_OscInitStruct.OscillatorType =
        RCC_OSCILLATORTYPE_HSE;
    RCC_OscInitStruct.HSEState =
        RCC_HSE_ON;
    RCC_OscInitStruct.HSEPredivValue =
        RCC_HSE_PREDIV_DIV1;
    RCC_OscInitStruct.HSIState =
        RCC_HSI_ON;
    RCC_OscInitStruct.PLL.PLLState =
        RCC_PLL_ON;
    RCC_OscInitStruct.PLL.PLLSource =
        RCC_PLLSOURCE_HSE;
    RCC_OscInitStruct.PLL.PLLMUL =
        RCC_PLL_MUL9;
    if (HAL_RCC_OscConfig(
            &RCC_OscInitStruct) != HAL_OK)
        Error_Handler();

    RCC_ClkInitStruct.ClockType =
        RCC_CLOCKTYPE_HCLK  |
        RCC_CLOCKTYPE_SYSCLK |
        RCC_CLOCKTYPE_PCLK1 |
        RCC_CLOCKTYPE_PCLK2;
    RCC_ClkInitStruct.SYSCLKSource =
        RCC_SYSCLKSOURCE_PLLCLK;
    RCC_ClkInitStruct.AHBCLKDivider =
        RCC_SYSCLK_DIV1;
    RCC_ClkInitStruct.APB1CLKDivider =
        RCC_HCLK_DIV2;
    RCC_ClkInitStruct.APB2CLKDivider =
        RCC_HCLK_DIV1;
    if (HAL_RCC_ClockConfig(
            &RCC_ClkInitStruct,
            FLASH_LATENCY_2) != HAL_OK)
        Error_Handler();

    PeriphClkInit.PeriphClockSelection =
        RCC_PERIPHCLK_ADC;
    PeriphClkInit.AdcClockSelection =
        RCC_ADCPCLK2_DIV6;
    if (HAL_RCCEx_PeriphCLKConfig(
            &PeriphClkInit) != HAL_OK)
        Error_Handler();
}

/* ════════════════════════════════════════════════ */
void Error_Handler(void)
{
    __disable_irq();
    while (1) {}
}

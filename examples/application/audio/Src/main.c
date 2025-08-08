/* Standard includes. */
#include <stdio.h>
#include <stdlib.h>
#include <assert.h>

#include "fr30xx.h"

/* FreeRTOS kernel includes. */
#include "FreeRTOS.h"
#include "task.h"

#include "codec.h"
#include "ff.h"
#include "co_util.h"
#include "audio_scene.h"
#include "ext_flash_program.h"

#include "app_config.h"
#include "app_at.h"
#include "app_task.h"
#include "app_rpmsg.h"

/* hardware handles */
#if DSP_CODE_LOAD_MODE == DSP_CODE_LOAD_FROM_SDCARD
extern SD_HandleTypeDef sdio_handle;
#endif
static UART_HandleTypeDef Uart3_handle;
static UART_HandleTypeDef dsp_uart_handle;

/* FreeRTOS task handle */
static TaskHandle_t monitor_task_handle;

#if DSP_CODE_LOAD_MODE == DSP_CODE_LOAD_FROM_SDCARD
/* file system */
static FATFS fs;

/* SD card status */
static bool sd_card_exist = false;
#endif

volatile unsigned int CPU_RunTime;
static uint8_t CPU_RunInfo[2048];

#if defined(__ARMCC_VERSION) || defined(__CC_ARM)
int fputc(int c, FILE *fp)
{
    uart_transmit(&Uart3_handle, (void *)&c, 1);

    return c;
}
#endif

#ifdef __GNUC__
int _write(int file, char *ptr, int len)
{
    uart_transmit(&Uart3_handle, (void *)ptr, len);
    return len;
}
#endif

static void monitor_task(void *arg)
{
    while(1) {
        vTaskDelay(10000);

        memset(CPU_RunInfo,0,2048);
        vTaskList((char *)&CPU_RunInfo);
        printf("---------------------------------------------\r\n");
        printf("name           	state     priority  stack     seq\r\n");
        printf("%s", CPU_RunInfo);
        printf("---------------------------------------------\r\n");
        
        memset(CPU_RunInfo,0,400);
        vTaskGetRunTimeStats((char *)&CPU_RunInfo);
        printf("name                counter             usage\r\n");
        printf("%s", CPU_RunInfo);
        printf("---------------------------------------------\r\n");
    }
}

#if DSP_CODE_LOAD_MODE == DSP_CODE_LOAD_FROM_DSP_FLASH
static uint32_t ext_flash_read_id(void)
{
    return flash_read_id(QSPI1);
}

static uint32_t ext_flash_write(uint32_t offset, uint32_t length, const uint8_t *buffer)
{
    flash_write(QSPI1, offset, length, buffer);
    return length;
}

static uint32_t ext_flash_read(uint32_t offset, uint32_t length, uint8_t *buffer)
{
    flash_read(QSPI1, offset, length, buffer);
    return length;
}

static void ext_flash_erase(uint32_t offset, uint32_t length)
{
    flash_erase(QSPI1, offset, length);
}

static const struct ext_flash_operator_t ext_flash_op = {
    .flash_init = ext_flash_read_id,
    .read = ext_flash_read,
    .write = ext_flash_write,
    .erase = ext_flash_erase,
    .chip_erase = NULL,
    .protect_disable = NULL,
    .protect_enable = NULL,
};

static void prog_uart_init(uint32_t bandrate)
{
    GPIO_InitTypeDef gpio_config;

    /* configure PB4 and PB5 to UART3 function */
    gpio_config.Pin = GPIO_PIN_4 | GPIO_PIN_5;
    gpio_config.Mode = GPIO_MODE_AF_PP;
    gpio_config.Pull = GPIO_PULLUP;
    gpio_config.Alternate = GPIO_FUNCTION_1;
    gpio_init(GPIOB, &gpio_config);

    /* UART3: used for Log and AT command */
    __SYSTEM_UART3_CLK_ENABLE();
    Uart3_handle.UARTx           = UART3;
    Uart3_handle.Init.BaudRate   = bandrate;
    Uart3_handle.Init.DataLength = UART_DATA_LENGTH_8BIT;
    Uart3_handle.Init.StopBits   = UART_STOPBITS_1;
    Uart3_handle.Init.Parity     = UART_PARITY_NONE;
    Uart3_handle.Init.FIFO_Mode  = UART_FIFO_ENABLE;
    Uart3_handle.TxCpltCallback  = NULL;
    Uart3_handle.RxCpltCallback  = NULL;
    uart_init(&Uart3_handle);
    NVIC_SetPriority(UART3_IRQn, 4);
}

static void prog_uart_read(uint8_t *data, uint16_t length)
{
    uart_receive(&Uart3_handle, data, length);
}

static uint16_t prog_uart_read_no_block(uint8_t *data, uint16_t length)
{
    int len = 0;
    UART_HandleTypeDef *huart = &Uart3_handle;

    while (len < length)
    {
        /* Rx ready */
        if (!(huart->UARTx->LSR.LSR_BIT.DR))
            break;
        /* receive data */
        data[len++] = huart->UARTx->DATA_DLL.DATA;
    }
    return len;
}

static void prog_uart_write(uint8_t *data, uint16_t length)
{
    uart_transmit(&Uart3_handle, data, length);
}

static const struct ext_flash_prog_uart_op_t ext_flash_prog_uart_op = {
    .init = prog_uart_init,
    .read = prog_uart_read,
    .read_no_block = prog_uart_read_no_block,
    .write = prog_uart_write,
};
#endif

__RAM_CODE void hw_clock_init(void)
{
    System_ClkConfig_t sys_clk_cfg;

    sys_clk_cfg.AUPLL_CFG.PLL_N = 8;
    sys_clk_cfg.AUPLL_CFG.PLL_M = 15205;
    sys_clk_cfg.AUPLL_CFG.PowerEn = 1;
    sys_clk_cfg.SPLL_CFG.PLL_N = 8;
    sys_clk_cfg.SPLL_CFG.PLL_M = 0;
    sys_clk_cfg.SPLL_CFG.PowerEn = 1;
    sys_clk_cfg.MCU_Clock_Source = MCU_CLK_SEL_SPLL_CLK;
    sys_clk_cfg.SOC_DIV = 1;
    sys_clk_cfg.MCU_DIV = 1;
    sys_clk_cfg.APB0_DIV = 1;
    sys_clk_cfg.APB1_DIV = 1;
    sys_clk_cfg.APB2_DIV = 1;
    sys_clk_cfg.APB3_DIV = 1;
    System_AUPLL_config(&sys_clk_cfg.AUPLL_CFG, 1000);
    System_SPLL_config(&sys_clk_cfg.SPLL_CFG, 1000);
    System_MCU_clock_Config(&sys_clk_cfg);
}

__RAM_CODE void hw_xip_flash_init(bool wake_up)
{
    System_XIPConfig_t xip_config;
    xip_config.CLK_SRC_SEL = XIP_CLK_SEL_SPLL;
    xip_config.DIV_SEL = QSPI_BAUDRATE_DIV_4;
    xip_config.RD_TYPE = FLASH_RD_TYPE_QUAD;
    xip_config.WR_TYPE = FLASH_WR_TYPE_SINGLE;
    system_xip_flash_init(&xip_config, false);
}

#if DSP_CODE_LOAD_MODE == DSP_CODE_LOAD_FROM_DSP_FLASH
__RAM_CODE void hw_dsp_xip_flash_init(bool wake_up)
{
    /* init QSPI1 for DSP XIP flash */
    __SYSTEM_QSPI1_CLK_SELECT_SPLL();
    __SYSTEM_QSPI1_CLK_ENABLE();

#if 0
    /* config OSPI pad to QSPI1 function, used to access DSP XIP flash */
    SYSTEM->OspiPadConfig.OSPI_FuncMux = 0x55555555;
    
    /* power on DSP flash */
    ool_write(0xfc, ool_read(0xfc) | 0x01);
#else
    {
        /* config PC12~PC15 to QSPI1 function, used to access DSP XIP flash */
        GPIO_InitTypeDef gpio_config;
        gpio_config.Pin = GPIO_PIN_12 | GPIO_PIN_13 | GPIO_PIN_14 | GPIO_PIN_15;
        gpio_config.Mode = GPIO_MODE_AF_PP;
        gpio_config.Pull = GPIO_PULLUP;
        gpio_config.Alternate = GPIO_FUNCTION_C;
        gpio_init(GPIOB, &gpio_config);
        gpio_config.Pin = GPIO_PIN_0 | GPIO_PIN_1;
        gpio_config.Mode = GPIO_MODE_AF_PP;
        gpio_config.Pull = GPIO_PULLUP;
        gpio_config.Alternate = GPIO_FUNCTION_C;
        gpio_init(GPIOC, &gpio_config);
    }
#endif

    /* configure QSPI1 controller, used to access DSP XIP flash */
    flash_init_controller(QSPI1, FLASH_RD_TYPE_QUAD_FAST, FLASH_WR_TYPE_SINGLE);
    __QSPI_DELAY_CS_START_SET(QSPI1, 4);
    __QSPI_DELAY_CS_END_SET(QSPI1, 4);
    flash_set_baudrate(QSPI1, QSPI_BAUDRATE_DIV_4);
    __QSPI_READ_CAPTURE_DELAY_SET(QSPI1, 0);
    flash_enable_quad(QSPI1);
}
#endif

int main( void )
{
    GPIO_InitTypeDef gpio_config;
    uint32_t error;
    
    system_delay_us(1000000);

    /* configure all interrupt priority to 2 */
    *(volatile uint32_t *)0xE000E400 = 0x40404040;
    *(volatile uint32_t *)0xE000E404 = 0x40404040;
    *(volatile uint32_t *)0xE000E408 = 0x40404040;
    *(volatile uint32_t *)0xE000E40C = 0x40404040;
    *(volatile uint32_t *)0xE000E410 = 0x40404040;
    *(volatile uint32_t *)0xE000E414 = 0x40404040;
    *(volatile uint32_t *)0xE000E418 = 0x40404040;
    *(volatile uint32_t *)0xE000E41C = 0x40404040;
    *(volatile uint32_t *)0xE000E420 = 0x40404040;
    *(volatile uint32_t *)0xE000E424 = 0x40404040;
    *(volatile uint32_t *)0xE000E428 = 0x40404040;
    *(volatile uint32_t *)0xE000E42C = 0x40404040;
    *(volatile uint32_t *)0xE000E430 = 0x40404040;
    *(volatile uint32_t *)0xE000E434 = 0x40404040;
    *(volatile uint32_t *)0xE000E438 = 0x40404040;
    *(volatile uint32_t *)0xE000E43C = 0x40404040;
    *(volatile uint32_t *)0xE000E440 = 0x40404040;
    
    pmu_init();
    ool_write(0xC3, 0x27);
    
    hw_clock_init();
    hw_xip_flash_init(false);
#if DSP_CODE_LOAD_MODE == DSP_CODE_LOAD_FROM_DSP_FLASH
    hw_dsp_xip_flash_init(false);
#endif

#if DSP_CODE_LOAD_MODE == DSP_CODE_LOAD_FROM_DSP_FLASH
    ext_flash_program(&ext_flash_op, &ext_flash_prog_uart_op);
#endif

    /* initialize uart for DSP UART */
    /* ========================================================== */
    /* =========         Uart LOG configuration         ========= */
    /* ========================================================== */
    /* configure PA4 and PA5 to UART1 function */
    gpio_config.Pin = GPIO_PIN_4 | GPIO_PIN_5;
    gpio_config.Mode = GPIO_MODE_AF_PP;
    gpio_config.Pull = GPIO_PULLUP;
    gpio_config.Alternate = GPIO_FUNCTION_1;
    gpio_init(GPIOA, &gpio_config);

    /* UART1: used for DSP Log  */
    __SYSTEM_UART1_CLK_ENABLE();
    dsp_uart_handle.UARTx = UART1;
    dsp_uart_handle.Init.BaudRate   = 921600;
    dsp_uart_handle.Init.DataLength = UART_DATA_LENGTH_8BIT;
    dsp_uart_handle.Init.StopBits   = UART_STOPBITS_1;
    dsp_uart_handle.Init.Parity     = UART_PARITY_NONE;
    dsp_uart_handle.Init.FIFO_Mode  = UART_FIFO_ENABLE;
    dsp_uart_handle.TxCpltCallback  = NULL;
    dsp_uart_handle.RxCpltCallback  = NULL;
    uart_init(&dsp_uart_handle);    

    /* configure PB4 and PB5 to UART3 function */
    gpio_config.Pin = GPIO_PIN_4 | GPIO_PIN_5;
    gpio_config.Mode = GPIO_MODE_AF_PP;
    gpio_config.Pull = GPIO_PULLUP;
    gpio_config.Alternate = GPIO_FUNCTION_1;
    gpio_init(GPIOB, &gpio_config);

    /* UART3: used for Log and AT command */
    __SYSTEM_UART3_CLK_ENABLE();
    Uart3_handle.UARTx = UART3;
    Uart3_handle.Init.BaudRate   = 921600;
    Uart3_handle.Init.DataLength = UART_DATA_LENGTH_8BIT;
    Uart3_handle.Init.StopBits   = UART_STOPBITS_1;
    Uart3_handle.Init.Parity     = UART_PARITY_NONE;
    Uart3_handle.Init.FIFO_Mode  = UART_FIFO_ENABLE;
    Uart3_handle.TxCpltCallback  = NULL;
    Uart3_handle.RxCpltCallback  = app_at_rx_done;
    uart_init(&Uart3_handle);
    NVIC_EnableIRQ(UART3_IRQn);
    NVIC_SetPriority(UART3_IRQn, 4);
    
    /* configure PB0~PB3 to I2S0 function */
    gpio_config.Pin = GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_2 | GPIO_PIN_3;
    gpio_config.Mode = GPIO_MODE_AF_PP;
    gpio_config.Pull = GPIO_PULLUP;
    gpio_config.Alternate = GPIO_FUNCTION_B;
    gpio_init(GPIOB, &gpio_config);
    
    /* configure PB10~PB11 to PDM1 function */
    gpio_config.Pin = GPIO_PIN_10 | GPIO_PIN_11;
    gpio_config.Mode = GPIO_MODE_AF_PP;
    gpio_config.Pull = GPIO_PULLUP;
    gpio_config.Alternate = GPIO_FUNCTION_A;
    gpio_init(GPIOB, &gpio_config);
    
    /* 
     * configure PA12~PA15 to DSP JTAG function
     * PA12->9
     * PA13->7
     * PA14->13
     * PA15->5
     */
    gpio_config.Pin = GPIO_PIN_12 | GPIO_PIN_13 | GPIO_PIN_14 | GPIO_PIN_15;
    gpio_config.Mode = GPIO_MODE_AF_PP;
    gpio_config.Pull = GPIO_PULLUP;
    gpio_config.Alternate = GPIO_FUNCTION_6;
    gpio_init(GPIOA, &gpio_config);

#if DSP_CODE_LOAD_MODE == DSP_CODE_LOAD_FROM_SDCARD
    /* configure PD10~PD15 to SDIO 1 */
    *(volatile uint32_t *)(0xE0050000+(0x74<<2)) |= 0x40;
    __SYSTEM_SDIOH1_CLK_ENABLE();
    gpio_config.Pin = GPIO_PIN_10 | GPIO_PIN_11 | GPIO_PIN_12 | GPIO_PIN_13 | GPIO_PIN_14 | GPIO_PIN_15;
    gpio_config.Mode = GPIO_MODE_AF_PP;
    gpio_config.Pull = GPIO_PULLUP;
    gpio_config.Alternate = GPIO_FUNCTION_6;
    gpio_init(GPIOD, &gpio_config);
    
    sdio_handle.SDx = SDIO1;
    sdio_handle.Init.ClockDiv  = 2;
    sdio_handle.Init.SpeedMode = SPEED_DS;
    error = SDCard_Init(&sdio_handle);
    if (error == 0) {
        error = SDCard_BusWidth_Select(&sdio_handle, SDIO_BUS_WIDTH_4BIT);
        if (error == 0) {
            f_mount(&fs, "4:", 1);
            sd_card_exist = true;
        }
    }
    assert(error == 0);
#endif

    /* set all interrupt priority to 2, GLOBAL_INT_DISABLE api disable interrupt with priority larger than 1. */
    NVIC_SetPriority(UART3_IRQn, 2);
    NVIC_SetPriority(IPC_MCU_IRQn, 2);
    NVIC_SetPriority(CODEC_IRQn, 2);
    NVIC_SetPriority(I2S0_IRQn, 2);
    NVIC_SetPriority(I2S1_IRQn, 2);
    NVIC_SetPriority(I2S2_IRQn, 2);
    NVIC_SetPriority(PDM0_IRQn, 2);
    NVIC_SetPriority(PDM1_IRQn, 2);
    NVIC_SetPriority(PDM2_IRQn, 2);
    NVIC_SetPriority(TIMER0_IRQn, 2);

    audio_scene_init(AUDIO_SCENE_TASK_STACK_SIZE, AUDIO_SCENE_TASK_PRIORITY);
    app_task_init();
    /* create user task */
    app_at_init(&Uart3_handle);
    NVIC_EnableIRQ(UART3_IRQn);

    printf("FR5090: start DSP, RPMSG and Audio Module test.\r\n");

    vTaskStartScheduler();

	return 0;
}

void vApplicationStackOverflowHook( TaskHandle_t pxTask, char *pcTaskName )
{
	assert(0);
}

void vApplicationTickHook( void )
{    
    CPU_RunTime++;
}

void uart3_irq(void)
{
    uart_IRQHandler(&Uart3_handle);
}

void timer0_irq(void)
{
    struct app_task_event *event;

    timer_int_clear(Timer0);

    event = app_task_event_alloc(APP_TASK_EVENT_7_5ms_TIMER, 0, false);
    if (event) {
        app_task_event_post(event, false);
    }
}

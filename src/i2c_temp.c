#include <stdint.h>

#include "fsl_device_registers.h"
#include "fsl_clock.h"
#include "fsl_power.h"
#include "fsl_i2c.h"

#include "pin_mux.h"
#include "xprintf.h"
#include "lm75.h"

#ifndef PORT_PIO0
#define PORT_PIO0 0u
#endif

#ifndef BLUE_LED_PIN
#define BLUE_LED_PIN 16u
#endif

#define CORE_PLL_HZ   (60000000u)
#define I2C_BAUDRATE  (100000u)

static volatile uint32_t g_ms;

void SysTick_Handler(void)
{
    if (g_ms) g_ms--;
}

static void delay_ms(uint32_t ms)
{
    g_ms = ms;
    while (g_ms) {}
}

static void uart_putch(uint8_t ch)
{
    while ((USART0->STAT & (1u << 2)) == 0u) {}  // TXRDY
    USART0->TXDAT = ch;
}

static void uart0_init(void)
{
    CLOCK_EnableClock(kCLOCK_Uart0);

    // 60MHz / 8 = 7.5MHz USART clock
    CLOCK_SetClkDivider(kCLOCK_DivUsartClk, 8U);

    // 7.5MHz/16 = 468750; 468750/(3+1)=117187.5 ~115200
    USART0->BRG = 3;
    USART0->CFG = 0x05; // Enable + 8N1
}

static void clock_init(void)
{
    POWER_DisablePD(kPDRUNCFG_PD_IRC_OUT);
    POWER_DisablePD(kPDRUNCFG_PD_IRC);

    CLOCK_Select(kSYSPLL_From_Irc);

    clock_sys_pll_t cfg;
    cfg.src = kCLOCK_SysPllSrcIrc;
    cfg.targetFreq = CORE_PLL_HZ;

    CLOCK_InitSystemPll(&cfg);
    CLOCK_SetMainClkSrc(kCLOCK_MainClkSrcSysPll);
    CLOCK_SetCoreSysClkDiv(1U);

    SystemCoreClockUpdate();
}

int main(void)
{
    uint8_t tx[2];
    uint8_t raw[2];

    InitPins();
    clock_init();

    // 1ms SysTick
    SysTick_Config(SystemCoreClock / 1000U);

    // UART -> xprintf
    uart0_init();
    xdev_out(uart_putch);

    // LED output
    GPIO->DIR[PORT_PIO0] |= (1u << BLUE_LED_PIN);
    GPIO->B[PORT_PIO0][BLUE_LED_PIN] = 1; // OFF (mavi LED genelde aktif-low)

    // I2C init
    CLOCK_EnableClock(kCLOCK_I2c0);

    i2c_master_config_t i2cCfg;
    I2C_MasterGetDefaultConfig(&i2cCfg);
    i2cCfg.baudRate_Bps = I2C_BAUDRATE;
    I2C_MasterInit(I2C0, &i2cCfg, SystemCoreClock);

    delay_ms(50);

    // -------- Part 1 LM75 setup --------
    tx[0] = LM75_CONF_PART1;
    (void)LM75_WriteReg(LM75_REG_CONF, tx, 1);

    tx[0] = LM75_TOS_C;   tx[1] = 0;
    (void)LM75_WriteReg(LM75_REG_TOS, tx, 2);

    tx[0] = LM75_THYST_C; tx[1] = 0;
    (void)LM75_WriteReg(LM75_REG_HYST, tx, 2);

    xprintf("I2C initialization complete.\r\n");

    // -------- 2 Hz reading --------
    while (1)
    {
        // “Veri gönderiyorum” göstergesi: yazdýrma anýnda LED ON
        GPIO->B[PORT_PIO0][BLUE_LED_PIN] = 0; // ON (aktif-low)

        (void)LM75_ReadReg(LM75_REG_TEMP, raw, 2);

        xprintf("T=");
        LM75_PrintTemp_XX_XXX(raw);
        xprintf(" deg C\r\n");

        GPIO->B[PORT_PIO0][BLUE_LED_PIN] = 1; // OFF

        delay_ms(500); // 2 Hz
    }
}
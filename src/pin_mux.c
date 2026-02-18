#include "fsl_common.h"
#include "fsl_iocon.h"
#include "fsl_swm.h"
#include "fsl_clock.h"
#include "pin_mux.h"

void InitPins(void)
{
    uint32_t cfg;

    CLOCK_EnableClock(kCLOCK_Iocon);
    CLOCK_EnableClock(kCLOCK_Swm);

    // ---------------- I2C0 (FIXED) ----------------
    // P0_10 -> I2C0_SCL
    cfg = (IOCON_PIO_INV_DI |
        IOCON_PIO_I2CMODE_FAST |
        IOCON_PIO_SMODE_BYPASS |
        IOCON_PIO_CLKDIV0);
    IOCON_PinMuxSet(IOCON, IOCON_INDEX_PIO0_10, cfg);
    SWM_SetFixedPinSelect(SWM0, kSWM_I2C0_SCL, true);

    // P0_11 -> I2C0_SDA
    cfg = (IOCON_PIO_INV_DI |
        IOCON_PIO_I2CMODE_FAST |
        IOCON_PIO_SMODE_BYPASS |
        IOCON_PIO_CLKDIV0);
    IOCON_PinMuxSet(IOCON, IOCON_INDEX_PIO0_11, cfg);
    SWM_SetFixedPinSelect(SWM0, kSWM_I2C0_SDA, true);

    // ---------------- UART0 (sadece TX) ----------------
    // P0_4 -> USART0_TXD (MOVABLE)
    cfg = (IOCON_PIO_MODE_PULLUP |
        IOCON_PIO_HYS_EN |
        IOCON_PIO_INV_DI |
        IOCON_PIO_OD_DI |
        IOCON_PIO_SMODE_BYPASS |
        IOCON_PIO_CLKDIV0);
    IOCON_PinMuxSet(IOCON, IOCON_INDEX_PIO0_4, cfg);
    SWM_SetMovablePinSelect(SWM0, kSWM_USART0_TXD, kSWM_PortPin_P0_4);

    // SWM ayarý bitti (istersen kapatabilirsin)
    CLOCK_DisableClock(kCLOCK_Swm);
}
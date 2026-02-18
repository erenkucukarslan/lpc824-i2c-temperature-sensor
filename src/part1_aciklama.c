// Bu dosyada standart tamsayi tiplerini (uint8_t, uint32_t gibi) kullanmak icin
#include <stdint.h>

// MCU (LPC824) register tanimlari burada
#include "fsl_device_registers.h"

// Saat/clock ayarlariyla ilgili fonksiyonlar burada
#include "fsl_clock.h"

// Guc yonetimi (power down ac/kapat vs.) fonksiyonlari burada
#include "fsl_power.h"

// I2C surucusu fonksiyonlari burada
#include "fsl_i2c.h"

// Pinleri hangi isleve bagladigimiz (UART/I2C/GPIO vs.) ayarlari burada
#include "pin_mux.h"

// xprintf: printf'in hafif versiyonu (UART'a yazdiracagiz)
#include "xprintf.h"

// LM75 sicaklik sensorunun hazir fonksiyonlari (reg yaz/oku, sicaklik yazdir)
#include "lm75.h"

// Eger PORT_PIO0 daha once tanimlanmadiysa, burada 0 yap
#ifndef PORT_PIO0
#define PORT_PIO0 0u
#endif

// Eger BLUE_LED_PIN daha once tanimlanmadiysa, burada 16 yap
#ifndef BLUE_LED_PIN
#define BLUE_LED_PIN 16u
#endif

// CPU saat hedefi: 60 MHz
#define CORE_PLL_HZ   (60000000u)

// I2C hizi: 100 kHz (standart I2C hizi)
#define I2C_BAUDRATE  (100000u)

// delay fonksiyonu icin kullanilan global sayac.
// volatile: bunu interrupt (kesme) degistirecek, derleyici "degismez" sanmasin diye.
static volatile uint32_t g_ms;

// SysTick kesmesi geldiginde otomatik calisan fonksiyon.
// Biz bunu "1ms'de bir" calisacak sekilde ayarliyoruz.
void SysTick_Handler(void)
{
    // g_ms sifir degilse 1 azalt
    if (g_ms) g_ms--;
}

// ms kadar bekleme fonksiyonu
static void delay_ms(uint32_t ms)
{
    // kac ms bekleyecegimizi sayaca koy
    g_ms = ms;

    // g_ms sifir olana kadar burada bos bos bekle
    // g_ms'yi SysTick_Handler her 1ms'de bir azaltacak
    while (g_ms) {}
}

// UART'a 1 tane karakter yollayan fonksiyon (xprintf bunu kullanacak)
static void uart_putch(uint8_t ch)
{
    // TXRDY: UART "gonderebilirim" diyene kadar bekle
    while ((USART0->STAT & (1u << 2)) == 0u) {}

    // Karakteri gonder
    USART0->TXDAT = ch;
}

// UART0'i baslatma fonksiyonu
static void uart0_init(void)
{
    // UART0 saatini ac (clock enable)
    CLOCK_EnableClock(kCLOCK_Uart0);

    // UART clock bolucu ayari:
    // 60MHz / 8 = 7.5MHz USART clock olacak
    CLOCK_SetClkDivider(kCLOCK_DivUsartClk, 8U);

    // Baud rate ayari:
    // 7.5MHz/16 = 468750
    // 468750/(3+1)=117187.5 ~115200 (yaklasik dogru)
    USART0->BRG = 3;

    // CFG = 0x05:
    // UART enable + 8N1 (8 bit, parity yok, 1 stop bit)
    USART0->CFG = 0x05;
}

// Sistem saatini 60MHz yapma fonksiyonu
static void clock_init(void)
{
    // IRC oscillator cikisini kapaliysa ac (power down disable)
    POWER_DisablePD(kPDRUNCFG_PD_IRC_OUT);

    // IRC oscillator kendisini de ac
    POWER_DisablePD(kPDRUNCFG_PD_IRC);

    // PLL kaynagi olarak IRC sec
    CLOCK_Select(kSYSPLL_From_Irc);

    // PLL ayari icin bir struct
    clock_sys_pll_t cfg;

    // PLL kaynagi: IRC
    cfg.src = kCLOCK_SysPllSrcIrc;

    // Hedef frekans: 60MHz
    cfg.targetFreq = CORE_PLL_HZ;

    // PLL'i bu ayarlarla baslat
    CLOCK_InitSystemPll(&cfg);

    // Ana clock kaynagini PLL yap
    CLOCK_SetMainClkSrc(kCLOCK_MainClkSrcSysPll);

    // Core clock bolucu: 1 (yani bolme yok)
    CLOCK_SetCoreSysClkDiv(1U);

    // SystemCoreClock degiskenini guncelle
    SystemCoreClockUpdate();
}

int main(void)
{
    // LM75'e yazmak icin 2 baytlik buffer
    uint8_t tx[2];

    // LM75'ten okumak icin 2 baytlik buffer
    uint8_t raw[2];

    // Pin mux ayarlarini yap (UART/I2C pinleri burada ayarlanmis olur)
    InitPins();

    // Clock'u 60MHz yap
    clock_init();

    // SysTick'i 1ms'de bir kesme uretecek sekilde ayarla
    SysTick_Config(SystemCoreClock / 1000U);

    // UART'i baslat
    uart0_init();

    // xprintf cikisini uart_putch fonksiyonuna bagla
    xdev_out(uart_putch);

    // LED pini output yap:
    // DIR register: 1 yaparsan output olur
    GPIO->DIR[PORT_PIO0] |= (1u << BLUE_LED_PIN);

    // LED'i ilk basta kapat:
    // Mavi LED genelde aktif-low: 1 = OFF, 0 = ON
    GPIO->B[PORT_PIO0][BLUE_LED_PIN] = 1;

    // I2C0 clock'unu ac
    CLOCK_EnableClock(kCLOCK_I2c0);

    // I2C master ayarlari icin config struct
    i2c_master_config_t i2cCfg;

    // Varsayilan I2C ayarlarini doldur
    I2C_MasterGetDefaultConfig(&i2cCfg);

    // I2C hizini 100kHz yap
    i2cCfg.baudRate_Bps = I2C_BAUDRATE;

    // I2C0'i baslat (master mod)
    I2C_MasterInit(I2C0, &i2cCfg, SystemCoreClock);

    // Sensorun kendine gelmesi icin biraz bekle
    delay_ms(50);

    // -------- Part 1 LM75 setup --------

    // LM75 config register'a yazilacak deger
    tx[0] = LM75_CONF_PART1;

    // LM75 configuration register'a 1 bayt yaz
    (void)LM75_WriteReg(LM75_REG_CONF, tx, 1);

    // TOS (over-temperature shutdown) ayari:
    // tx[0] = TOS degeri (C formatinda), tx[1] = alt bayt (burada 0)
    tx[0] = LM75_TOS_C;
    tx[1] = 0;

    // TOS register'a 2 bayt yaz
    (void)LM75_WriteReg(LM75_REG_TOS, tx, 2);

    // THYST (hysteresis) ayari:
    tx[0] = LM75_THYST_C;
    tx[1] = 0;

    // HYST register'a 2 bayt yaz
    (void)LM75_WriteReg(LM75_REG_HYST, tx, 2);

    // Terminale bilgi yaz
    xprintf("I2C initialization complete.\r\n");

    // -------- 2 Hz reading --------
    while (1)
    {
        // "Su an veri okuyorum/yaziyorum" gostergesi:
        // LED ON (aktif-low oldugu icin 0 yaziyoruz)
        GPIO->B[PORT_PIO0][BLUE_LED_PIN] = 0;

        // LM75 TEMP register'ini oku (2 bayt gelir)
        (void)LM75_ReadReg(LM75_REG_TEMP, raw, 2);

        // "T=" yaz
        xprintf("T=");

        // Okunan 2 bayti XX.XXX formatinda sicakliga cevirip yazdir
        LM75_PrintTemp_XX_XXX(raw);

        // Birim yaz ve satir atla
        xprintf(" deg C\r\n");

        // LED OFF (aktif-low oldugu icin 1 yaziyoruz)
        GPIO->B[PORT_PIO0][BLUE_LED_PIN] = 1;

        // 500ms bekle -> saniyede 2 kere okuma (2 Hz)
        delay_ms(500);
    }
}


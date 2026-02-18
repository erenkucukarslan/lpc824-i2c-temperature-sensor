// Experiment 5 - PART 2                                                   // Deney 5 Part 2: terminalden komut alip sicaklik yazdiriyoruz

#include <stdint.h>                                                        // uint8_t, int32_t gibi tipler icin
#include <stdbool.h>                                                       // true/false icin

#include "fsl_device_registers.h"                                          // LPC824 register tanimlari
#include "fsl_power.h"                                                     // guc (power) ayar fonksiyonlari
#include "fsl_clock.h"                                                     // clock/PLL ayar fonksiyonlari
#include "fsl_i2c.h"                                                       // I2C master fonksiyonlari
#include "fsl_swm.h"                                                       // SWM (pin mapping) registerlari
#include "fsl_iocon.h"                                                     // IOCON (pin elektriksel ayarlari)

#include "pin_mux.h"                                                       // InitPins() burada: UART pinlerini mapliyor
#include "xprintf.h"                                                       // xprintf / xdev_in / xdev_out
#include "lm75.h"                                                          // LM75_Read_Reg ve register adresleri

#define CORE_CLOCK_HZ              (30000000U)                              // CPU core hedefi: 30 MHz
#define I2C_MASTER_CLOCK_FREQUENCY (12000000U)                              // I2C clock kaynagi: 12 MHz (IRC)
#define I2C_BAUDRATE_BPS           (100000U)                                // I2C hizi: 100 kHz

#define PORT_PIO0   0                                                      // GPIO port numarasi: PIO0
#define RED_LED_PIN 17                                                     // Kirmizi LED hangi pindeyse: burada 17 yaziyor

#define T_ON_mC  32000                                                     // 32.000 C ustu -> LED yak
#define T_OFF_mC 30000                                                     // 30.000 C alti -> LED sondur

static volatile uint32_t g_delayMs;                                        // delay icin 1ms sayaci (interrupt azaltacak)

// UART'tan 1 karakter gonderme
static void uart_putch(uint8_t c)                                          // UART'a tek byte gonder
{
    while ((USART0->STAT & (1u << 2)) == 0u) {}                            // TX hazir olana kadar bekle (TXRDY bit2)
    USART0->TXDAT = c;                                                     // Byte'i gonder
}

// UART'tan 1 karakter alma (bloklayici)
static int uart_getch(void)                                                // UART'tan tek byte oku (bekleyerek)
{
    while ((USART0->STAT & (1u << 0)) == 0u) {}                            // RX gelene kadar bekle (RXRDY bit0)
    return (int)(USART0->RXDAT & 0xFFu);                                   // Gelen byte'i dondur
}

// UART0'i 115200'e ayarla
static void uart0_init_115200(void)                                        // UART0 ac ve 115200 ayarla
{
    CLOCK_EnableClock(kCLOCK_Uart0);                                       // UART0 periferik clock'unu ac

    SYSCON->UARTCLKDIV  = 25;                                              // UART clock bolucu (senin calisan ayarin)
    SYSCON->UARTFRGDIV  = 0xFF;                                            // UART fractional divider ayari
    SYSCON->UARTFRGMULT = 77;                                              // UART fractional multiplier ayari

    USART0->BRG = 0;                                                       // Baud register (burada 0 birakilmis)
    USART0->CFG = 0b00000101;                                              // UART enable + 8N1 (8 bit, parity yok, 1 stop)
}

// SysTick interrupt: her 1ms burada calisir
void SysTick_Handler(void)                                                 // 1ms'de bir cagrilan interrupt
{
    if (g_delayMs) g_delayMs--;                                            // Bekleme sayaci varsa 1 azalt
}

// ms cinsinden bekleme
static void delay_ms(uint32_t ms)                                          // ms kadar bekle
{
    g_delayMs = ms;                                                        // Sayac baslat
    while (g_delayMs) {}                                                   // Sayac sifir olana kadar bekle
}

// LM75'ten gelen 2 byte -> milliC donusumu
static int32_t lm75_raw_to_milliC(const uint8_t *buf)                      // LM75 raw verisini milliC'ye cevir
{
    int16_t raw = (int16_t)(((uint16_t)buf[0] << 8) | buf[1]);             // 2 byte'i birlestir (MSB<<8 + LSB)
    raw >>= 5;                                                             // LM75'te sicaklik 11-bit: saga kaydir
    return (int32_t)raw * 125;                                             // 0.125C adim -> 125 milliC
}

// Temperature'i "T=xx.xxx" formatinda yazdir
static void print_T_milli(int32_t mVal, char unit)                         // mVal milli derece, unit: 'C' veya 'F'
{
    int neg = (mVal < 0);                                                  // Negatif mi?
    int32_t a = neg ? -mVal : mVal;                                        // Negatifse mutlak degeri al

    int32_t whole = a / 1000;                                              // Tam kismi (or: 32123 -> 32)
    int32_t frac  = a % 1000;                                              // Ondalik kismi (or: 32123 -> 123)

    if (neg) xprintf("T=-%02ld.%03ld deg %c\r\n", (long)whole, (long)frac, unit); // Negatif yazdir
    else     xprintf("T=%02ld.%03ld deg %c\r\n",  (long)whole, (long)frac, unit); // Pozitif yazdir
}

// Kirmizi LED'i GPIO olarak hazirla
static void red_led_init(void)                                             // LED pini output yapilacak
{
    GPIO->DIR[PORT_PIO0] |= (1u << RED_LED_PIN);                           // LED pinini output yap
    GPIO->B[PORT_PIO0][RED_LED_PIN] = 0;                                   // LED'i kapali baslat
}

// LED'i yak
static void red_led_on(void)                                               // LED ON
{
    GPIO->B[PORT_PIO0][RED_LED_PIN] = 1;                                   // Pini 1 yap -> LED yan
}

// LED'i sondur
static void red_led_off(void)                                              // LED OFF
{
    GPIO->B[PORT_PIO0][RED_LED_PIN] = 0;                                   // Pini 0 yap -> LED son
}

// 32 ustu yak, 30 alti sondur (arada durum korunur)
static void update_red_led_hysteresis(int32_t mC)                          // mC: sicaklik milliC
{
    static uint8_t red_on_state = 0;                                       // LED su an yaniyor mu? (0/1)

    if (!red_on_state && (mC >= T_ON_mC)) {                                // LED kapali ve 32C ustune ciktiysa
        red_led_on();                                                      // LED yak
        red_on_state = 1;                                                  // Durumu "yaniyor" yap
    }
    else if (red_on_state && (mC <= T_OFF_mC)) {                           // LED yaniyor ve 30C altina indiyse
        red_led_off();                                                     // LED sondur
        red_on_state = 0;                                                  // Durumu "kapali" yap
    }
    // 30-32 arasi: hicbir sey yapmiyoruz -> LED neyse o kaliyor
}

// I2C pinlerini aktif et + open-drain ayarla
static void i2c0_pin_enable(void)                                          // I2C pin ayari
{
    CLOCK_EnableClock(kCLOCK_Swm);                                         // SWM clock ac (pin enable registeri icin)
    SWM0->PINENABLE0 &= ~((1u << 11) | (1u << 12));                        // I2C0_SDA (bit11) ve I2C0_SCL (bit12) enable yap
    CLOCK_DisableClock(kCLOCK_Swm);                                        // SWM clock kapat (istersen acik da kalabilir)

    CLOCK_EnableClock(kCLOCK_Iocon);                                       // IOCON clock ac (pin elektriksel ayari icin)
    uint32_t cfg = 0x20u | 0x400u;                                         // HYS_EN (0x20) + OD_EN (0x400) -> I2C icin open-drain

    IOCON_PinMuxSet(IOCON, IOCON_INDEX_PIO0_10, cfg);                      // PIO0_10 = SCL pin ayari
    IOCON_PinMuxSet(IOCON, IOCON_INDEX_PIO0_11, cfg);                      // PIO0_11 = SDA pin ayari
}

// Ana program
int main(void)                                                             // Program buradan baslar
{
    InitPins();                                                            // UART pin mapping (TX/RX hangi pin) ayarla

    POWER_DisablePD(kPDRUNCFG_PD_IRC_OUT);                                  // IRC cikisini power-down'dan cikar
    POWER_DisablePD(kPDRUNCFG_PD_IRC);                                      // IRC'yi power-down'dan cikar
    CLOCK_Select(kSYSPLL_From_Irc);                                         // PLL kaynagi olarak IRC sec

    clock_sys_pll_t pllCfg;                                                // PLL ayar struct'i
    pllCfg.src = kCLOCK_SysPllSrcIrc;                                      // PLL kaynagi IRC
    pllCfg.targetFreq = CORE_CLOCK_HZ * 2;                                 // PLL hedefi (sonra bolunecek mantigiyla)
    CLOCK_InitSystemPll(&pllCfg);                                          // PLL'i baslat
    CLOCK_SetMainClkSrc(kCLOCK_MainClkSrcSysPll);                          // Main clock kaynagini PLL yap
    CLOCK_SetCoreSysClkDiv(1U);                                            // Core clock divider ayarla
    SystemCoreClockUpdate();                                               // SystemCoreClock degiskenini guncelle

    if (SysTick_Config(SystemCoreClock / 1000U)) {                         // SysTick'i 1ms olacak sekilde kur
        while (1) {}                                                       // Eger hata varsa burada kitlen
    }

    uart0_init_115200();                                                   // UART0'i 115200 baslat
    xdev_out(uart_putch);                                                  // xprintf ciktisi UART'tan gitsin
    xdev_in(uart_getch);                                                   // xprintf input'u UART'tan gelsin

    red_led_init();                                                        // Kirmizi LED pinini output yap

    i2c0_pin_enable();                                                     // I2C pinlerini enable + open-drain yap
    CLOCK_EnableClock(kCLOCK_I2c0);                                        // I2C0 clock ac

    i2c_master_config_t masterConfig;                                      // I2C config struct
    I2C_MasterGetDefaultConfig(&masterConfig);                             // Default ayarlari yukle
    masterConfig.baudRate_Bps = I2C_BAUDRATE_BPS;                          // I2C hizini 100k yap
    I2C_MasterInit(I2C0, &masterConfig, I2C_MASTER_CLOCK_FREQUENCY);       // I2C0'i master olarak baslat

    i2c_master_handle_t i2cHandle;                                         // I2C handle (non-blocking API icin)
    I2C_MasterTransferCreateHandle(I2C0, &i2cHandle, NULL, NULL);          // Handle olustur (callback yok: NULL)

    uint8_t rxbuf[2];                                                      // LM75 sicaklik okumasi icin 2 byte buffer

    delay_ms(50);                                                          // Sistem otursun diye kisa bekle

    xprintf("\r\nEX5 PART2 - LM75 Temp (C/F select)\r\n");                  // Baslik yazdir
    xprintf("Type 'c' for Celsius or 'f' for Fahrenheit.\r\n");            // Kullaniciya ne basacagini soyle
    xprintf("Red LED: ON >= 32C, OFF <= 30C\r\n");                          // LED kuralini yazdir

    while (1)                                                              // Sonsuz dongu: hep komut bekle
    {
        int ch = uart_getch();                                             // Terminalden 1 karakter bekle ve al

        if (ch == '\r' || ch == '\n') continue;                            // Enter gelirse yok say (bos komut)

        if (ch == 'c' || ch == 'C')                                        // Kullanici C istediyse
        {
            if (LM75_Read_Reg(LM75_REG_TEMP, rxbuf, 2, &i2cHandle) == 0) {  // LM75 temp register'ini oku (2 byte)
                int32_t mC = lm75_raw_to_milliC(rxbuf);                    // Okunan veriyi milliC'ye cevir
                update_red_led_hysteresis(mC);                             // LED'i 32/30 kuralina gore guncelle
                print_T_milli(mC, 'C');                                    // Sicakligi C olarak yazdir
            } else {
                xprintf("I2C read error\r\n");                             // I2C okuma hatasi mesaji
            }
        }
        else if (ch == 'f' || ch == 'F')                                   // Kullanici F istediyse
        {
            if (LM75_Read_Reg(LM75_REG_TEMP, rxbuf, 2, &i2cHandle) == 0) {  // LM75'ten yine sicaklik oku
                int32_t mC = lm75_raw_to_milliC(rxbuf);                    // once C'yi bul (cunku sensor C gibi geliyor)
                update_red_led_hysteresis(mC);                             // LED kurali yine C uzerinden (32/30)
                int32_t mF = (mC * 9) / 5 + 32000;                         // F = C*9/5 + 32 (hepsi milli olcekte)
                print_T_milli(mF, 'F');                                    // Sicakligi F olarak yazdir
            } else {
                xprintf("I2C read error\r\n");                             // I2C okuma hatasi
            }
        }
        else                                                               // Baska bir tussa
        {
            // hicbir sey yapma                                             // Yanlis tusa basinca sessiz kal
        }
    }
}


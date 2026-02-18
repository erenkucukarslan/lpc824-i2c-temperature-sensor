#ifndef _PIN_MUX_H_
#define _PIN_MUX_H_

void InitPins(void);

/* Bu projede kullandýðýmýz IOCON alanlarý için minimum tanýmlar */
#define IOCON_PIO_CLKDIV0       0x00u
#define IOCON_PIO_HYS_EN        0x20u
#define IOCON_PIO_I2CMODE_FAST  0x00u
#define IOCON_PIO_INV_DI        0x00u
#define IOCON_PIO_MODE_PULLUP   0x10u
#define IOCON_PIO_OD_DI         0x00u
#define IOCON_PIO_SMODE_BYPASS  0x00u

#endif
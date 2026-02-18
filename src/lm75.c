#include "lm75.h"
#include "fsl_i2c.h"
#include "xprintf.h"

static int32_t lm75_raw_to_milliC(const uint8_t raw[2])
{
    int16_t v = (int16_t)(((uint16_t)raw[0] << 8) | raw[1]);
    v >>= 5;                 // LSB = 0.125C
    return (int32_t)v * 125; // milliC
}

static void print_milliC(int32_t mC)
{
    int neg = (mC < 0);
    int32_t a = neg ? -mC : mC;

    int32_t ip = a / 1000;
    int32_t fp = a % 1000;

    if (neg) xprintf("-");
    xprintf("%d.", ip);

    if (fp < 10)       xprintf("00%d", fp);
    else if (fp < 100) xprintf("0%d", fp);
    else               xprintf("%d", fp);
}

void LM75_PrintTemp_XX_XXX(const uint8_t raw[2])
{
    print_milliC(lm75_raw_to_milliC(raw));
}

int LM75_WriteReg(uint8_t reg, const uint8_t* data, uint32_t len)
{
    i2c_master_transfer_t x = { 0 };
    x.slaveAddress = LM75_ADDR;
    x.direction = kI2C_Write;
    x.subaddress = reg;
    x.subaddressSize = 1;
    x.data = (uint8_t*)data;
    x.dataSize = len;
    x.flags = kI2C_TransferDefaultFlag;

    return (I2C_MasterTransferBlocking(I2C0, &x) == kStatus_Success) ? 0 : -1;
}

int LM75_ReadReg(uint8_t reg, uint8_t* data, uint32_t len)
{
    i2c_master_transfer_t x = { 0 };
    x.slaveAddress = LM75_ADDR;
    x.direction = kI2C_Read;
    x.subaddress = reg;
    x.subaddressSize = 1;
    x.data = data;
    x.dataSize = len;
    x.flags = kI2C_TransferDefaultFlag;

    return (I2C_MasterTransferBlocking(I2C0, &x) == kStatus_Success) ? 0 : -1;
}
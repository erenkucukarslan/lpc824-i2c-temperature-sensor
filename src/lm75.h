#ifndef LM75_H
#define LM75_H

#include <stdint.h>

#define LM75_ADDR      (0x48u)

#define LM75_REG_TEMP  (0x00u)
#define LM75_REG_CONF  (0x01u)
#define LM75_REG_HYST  (0x02u)
#define LM75_REG_TOS   (0x03u)

// Part 1 requirements
#define LM75_CONF_PART1   (0x10u)
#define LM75_TOS_C        (32u)
#define LM75_THYST_C      (30u)

int  LM75_WriteReg(uint8_t reg, const uint8_t* data, uint32_t len);
int  LM75_ReadReg(uint8_t reg, uint8_t* data, uint32_t len);

void LM75_PrintTemp_XX_XXX(const uint8_t raw[2]); // only prints XX.XXX

#endif
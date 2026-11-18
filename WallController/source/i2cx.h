//*****************************************************
//  Copyright		:
//
//
//  Name			: i2c3
//  Application		:
//  Description		: controls the i2c3
//
//  Author			: M. Stottelaar
//
//  Date			: 15-08-2025
//  Modified		: 
//*****************************************************


// Compiler

// Processor

// Notes

#ifndef	I2C3_H
#define I2C3_H
						   

//*****************************************************
//*  INCLUDE FILES
//*****************************************************

#include <stdint.h>
#include <stdbool.h>
#include "fsl_common.h"

//*****************************************************
//*  DEFINED DATA
//*****************************************************


//*****************************************************
//*  Variables
//*****************************************************

//*****************************************************
//*  Function Prototyping
//*****************************************************

bool I2CX_Init(I2C_Type * bus);
status_t I2CX_Read(I2C_Type * bus, uint8_t slaveAddress, uint8_t *data, size_t length);
status_t I2CX_Write(I2C_Type * bus, uint8_t slaveAddress, uint8_t *data, size_t length);
status_t I2CX_WriteSub(I2C_Type * bus, uint8_t slaveAddress, uint16_t reg, uint8_t *writeBuf, size_t writeLen);
status_t I2CX_ReadSub(I2C_Type * bus, uint8_t slaveAddress, uint16_t reg, uint8_t *readBuf, size_t readLen);


#endif

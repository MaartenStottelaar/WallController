//*****************************************************
//  Copyright		:
//
//
//  Name			: I2C3
//  Application		:
//  Description		: controls the I2C3
//
//  Author			: M. Stottelaar
//
//  Date			: 15-08-2025
//  Modified		: 
//*****************************************************


// Compiler

// Processor

// Notes

						   
//*****************************************************
//*  INCLUDE FILES
//*****************************************************

#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include "fsl_i2c.h"
#include "pin_mux.h"
#include "clock_config.h"

//*****************************************************
//*  DEFINED DATA
//*****************************************************
#define I2C_BAUDRATE		400000
//*****************************************************
//*  Typedef
//*****************************************************


//*****************************************************
//*  Variables
//*****************************************************


//*****************************************************
//*  Function Prototyping
//*****************************************************



//*****************************************************
//*  Function area
//*****************************************************

//*****************************************************
// Local functions
//*****************************************************

//*****************************************************
// Global functions
//*****************************************************

//*****************************************************
// \brief
//
// \param
//
// \return
//*****************************************************

#include "fsl_i2c.h"
#include <stdio.h>

void I2C_Scan(I2C_Type *base)
{
    i2c_master_transfer_t transfer;
    status_t status;

    printf("\r\nI2C Scanner started\r\n");

    printf("    ");
    for (uint8_t i = 0; i < 16; i++)
    {
        printf("%02X ", i);
    }
    printf("\r\n");

    for (uint8_t addr = 0x08; addr <= 0x77; addr++)
    {
        transfer.slaveAddress   = addr;
        transfer.direction      = kI2C_Write;
        transfer.subaddress     = 0;
        transfer.subaddressSize = 0;
        transfer.data           = NULL;
        transfer.dataSize       = 0;
        transfer.flags          = kI2C_TransferDefaultFlag;

        status = I2C_MasterTransferBlocking(base, &transfer);

        if (status == kStatus_Success)
        {
            printf("I2C device found at 0x%02X\r\n", addr);
        }
    }

    printf("I2C Scanner finished\r\n");
}
bool I2CX_Init(I2C_Type * bus)
{
	i2c_master_config_t masterConfig;
	if (bus== I2C0)
	{
		CLOCK_AttachClk(kFRO12M_to_FLEXCOMM0);
	} else if (bus== I2C1) {
		CLOCK_AttachClk(kFRO12M_to_FLEXCOMM1);
	} else if (bus== I2C2) {
		CLOCK_AttachClk(kFRO12M_to_FLEXCOMM2);
	} else if (bus== I2C3) {
		CLOCK_AttachClk(kFRO12M_to_FLEXCOMM3);
	} else if (bus== I2C4) {
		CLOCK_AttachClk(kFRO12M_to_FLEXCOMM4);
	} else if (bus== I2C5) {
		CLOCK_AttachClk(kFRO12M_to_FLEXCOMM5);
	} else if (bus== I2C6) {
		CLOCK_AttachClk(kFRO12M_to_FLEXCOMM6);
//	} else if (bus== I2C7) {
//		CLOCK_AttachClk(kFRO12M_to_FLEXCOMM7);
//	}
	} else {
		return false;
	}

	I2C_MasterGetDefaultConfig(&masterConfig);
	masterConfig.baudRate_Bps = I2C_BAUDRATE;

	I2C_MasterInit(bus, &masterConfig, 12000000);

	//I2C_Scan(bus);
	return true;
}



//*****************************************************
// \brief
//
// \param
//
// \return
//*****************************************************

status_t I2CX_Read(I2C_Type * bus, uint8_t slaveAddress, uint8_t *data, size_t length)
{
    i2c_master_transfer_t transfer = {
        .slaveAddress   = slaveAddress,
        .direction      = kI2C_Read,
        .subaddress     = 0,
        .subaddressSize = 0,
        .data           = data,
        .dataSize       = length,
        .flags          = kI2C_TransferDefaultFlag,
    };
    return I2C_MasterTransferBlocking(bus, &transfer);
}

//*****************************************************
// \brief
//
// \param
//
// \return
//*****************************************************

status_t I2CX_Write(I2C_Type * bus, uint8_t slaveAddress, uint8_t *data, size_t length)
{
    i2c_master_transfer_t transfer = {
        .slaveAddress   = slaveAddress,
        .direction      = kI2C_Write,
        .subaddress     = 0,
        .subaddressSize = 0,
        .data           = data,
        .dataSize       = length,
        .flags          = kI2C_TransferDefaultFlag,
    };
    status_t status= I2C_MasterTransferBlocking(bus, &transfer);
    return status;
}

//*****************************************************
// \brief
//
// \param
//
// \return
//*****************************************************

status_t I2CX_WriteSub(I2C_Type * bus, uint8_t slaveAddress, uint16_t reg, uint8_t *writeBuf, size_t writeLen)
{
	i2c_master_transfer_t xfer;
	status_t result;

	// Step one, send register address
	xfer.slaveAddress   = slaveAddress;
	xfer.direction      = kI2C_Write;
	xfer.subaddressSize = 2;
	xfer.subaddress 	= reg;
	xfer.data           = writeBuf;
	xfer.dataSize       = writeLen;
	xfer.flags          = kI2C_TransferDefaultFlag;
	result= I2C_MasterTransferBlocking(bus, &xfer);

	return result;
}

//*****************************************************
// \brief
//
// \param
//
// \return
//*****************************************************

status_t I2CX_ReadSub(I2C_Type * bus, uint8_t slaveAddress, uint16_t reg, uint8_t *readBuf, size_t readLen)
{
	i2c_master_transfer_t xfer;
	status_t result;

	// send register address, no stop
	xfer.slaveAddress   = slaveAddress;
	xfer.direction      = kI2C_Read;
	xfer.subaddress		= reg;
	xfer.subaddressSize = 2;
	xfer.data           = readBuf;
	xfer.dataSize       = readLen;
	xfer.flags          = kI2C_TransferNoStopFlag;
	result= I2C_MasterTransferBlocking(bus, &xfer);

	return result;
}

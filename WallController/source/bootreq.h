//*****************************************************
//  Name            : bootreq.h
//  Application     : WallController
//  Description     : request the RS485 bootloader (WallControllerBootloader) and reset.
//                    Uses the RAM flag documented in WallControllerBootloader/README.md:
//                    the last 16 bytes of SRAMX (0x04003FF0) must not be used by anything else.
//*****************************************************

#ifndef BOOTREQ_H
#define BOOTREQ_H

void BOOTREQ_RebootToBootloader(void) __attribute__((noreturn));

#endif /* BOOTREQ_H */

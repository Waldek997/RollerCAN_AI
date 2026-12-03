/*
 * RollerCAN_Port.h
 *
 *  Created on: Nov 19, 2026
 *      Author: nicni
 */

#ifndef INC_ROLLERCAN_PORT_H_
#define INC_ROLLERCAN_PORT_H_

#include "RollerCAN.h"
#include <stdint.h>
#include <stdbool.h>

#define ROLLERCAN_PORT_MAX_DEVICES (2)	// needs ExtFiltersNbr >= 2 + this in FDCAN1
#define ROLLERCAN_PORT_TX_STUCK_MS (50)	// TX FIFO full this long = nobody ACKs, drop the queue

// Sets the global reject filter and the shared filters, starts FDCAN1. Call once before RollerCAN_Init().
void RollerCAN_Port_Init(void);
// Registers a motor handle for frame dispatch in the RX interrupt. Call before RollerCAN_Init().
bool RollerCAN_Port_AddDevice(RollerCAN_t* R);
// SendCallback for RollerCAN_Init(): queues one frame, false when the TX FIFO is full.
bool RollerCAN_Port_Send(uint32_t Id, const uint8_t* Data);
// FilterCallback for RollerCAN_Init(): adds a HW filter for read replies of NodeId.
bool RollerCAN_Port_AddFilter(uint8_t NodeId);
// Call in every main loop pass: bus-off recovery and stuck TX FIFO.
void RollerCAN_Port_Process(void);
// Errors counted in the port: failed RX read, bus-off, dropped TX queue.
uint32_t RollerCAN_Port_GetErrorCount(void);

#endif /* INC_ROLLERCAN_PORT_H_ */

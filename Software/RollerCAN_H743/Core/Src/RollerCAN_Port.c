/*
 * RollerCAN_Port.c
 *
 *  Created on: Nov 19, 2026
 *      Author: nicni
 */
// Glue between the RollerCAN module and FDCAN1 (HAL callbacks, filters, TX).
// Rules put this file in App/Src; it stays in Core/Src until the project gets App/ in its build paths.
#include "RollerCAN_Port.h"
#include "fdcan.h"
#include "main.h"

#define ROLLERCAN_PORT_FILTER_DISCOVERY (0)	// discovery replies: broadcast ID in bits 0-7
#define ROLLERCAN_PORT_FILTER_STATUS (1)	// status replies: host ID in bits 0-7
#define ROLLERCAN_PORT_FILTER_FIRST_NODE (2)	// read replies: motor ID in bits 0-7, one per motor
#define ROLLERCAN_PORT_ID_MASK (0x000000FF)	// filters compare bits 0-7 only

static RollerCAN_t* PortDevices[ROLLERCAN_PORT_MAX_DEVICES];
static uint8_t PortDeviceCount;
static uint32_t PortNextFilter = ROLLERCAN_PORT_FILTER_FIRST_NODE;
static volatile bool PortBusOff;
static volatile uint32_t PortErrorCount;
static bool PortTxFull;
static uint32_t PortTxFullTick;

static bool RollerCAN_Port_ConfigFilter(uint32_t Index, uint32_t Id)
{
	FDCAN_FilterTypeDef filter = {0};

	filter.IdType = FDCAN_EXTENDED_ID;
	filter.FilterIndex = Index;
	filter.FilterType = FDCAN_FILTER_MASK;
	filter.FilterConfig = FDCAN_FILTER_TO_RXFIFO0;
	filter.FilterID1 = Id;
	filter.FilterID2 = ROLLERCAN_PORT_ID_MASK;

	return (HAL_FDCAN_ConfigFilter(&hfdcan1, &filter) == HAL_OK);
}

void RollerCAN_Port_Init(void)
{
	// frames that match no filter are dropped; must be set before HAL_FDCAN_Start()
	if(HAL_FDCAN_ConfigGlobalFilter(&hfdcan1, FDCAN_REJECT, FDCAN_REJECT, FDCAN_REJECT_REMOTE, FDCAN_REJECT_REMOTE) != HAL_OK)
	{
		Error_Handler();
	}
	if(RollerCAN_Port_ConfigFilter(ROLLERCAN_PORT_FILTER_DISCOVERY, ROLLERCAN_BROADCAST_ID) == false)
	{
		Error_Handler();
	}
	if(RollerCAN_Port_ConfigFilter(ROLLERCAN_PORT_FILTER_STATUS, ROLLERCAN_HOST_ID) == false)
	{
		Error_Handler();
	}
	if(HAL_FDCAN_Start(&hfdcan1) != HAL_OK)
	{
		Error_Handler();
	}
	if(HAL_FDCAN_ActivateNotification(&hfdcan1, FDCAN_IT_RX_FIFO0_NEW_MESSAGE | FDCAN_IT_BUS_OFF, 0) != HAL_OK)
	{
		Error_Handler();
	}
}

bool RollerCAN_Port_AddDevice(RollerCAN_t* R)
{
	if(R == NULL || PortDeviceCount >= ROLLERCAN_PORT_MAX_DEVICES)
	{
		return false;
	}
	PortDevices[PortDeviceCount] = R;
	PortDeviceCount++;
	return true;
}

bool RollerCAN_Port_Send(uint32_t Id, const uint8_t* Data)
{
	FDCAN_TxHeaderTypeDef txHeader = {0};

	if(Data == NULL)
	{
		return false;
	}
	if(HAL_FDCAN_GetTxFifoFreeLevel(&hfdcan1) == 0U)
	{
		return false;	// BUSY, never wait here
	}
	txHeader.Identifier = Id;
	txHeader.IdType = FDCAN_EXTENDED_ID;
	txHeader.TxFrameType = FDCAN_DATA_FRAME;
	txHeader.DataLength = FDCAN_DLC_BYTES_8;
	txHeader.ErrorStateIndicator = FDCAN_ESI_ACTIVE;
	txHeader.BitRateSwitch = FDCAN_BRS_OFF;
	txHeader.FDFormat = FDCAN_CLASSIC_CAN;
	txHeader.TxEventFifoControl = FDCAN_NO_TX_EVENTS;
	txHeader.MessageMarker = 0;

	return (HAL_FDCAN_AddMessageToTxFifoQ(&hfdcan1, &txHeader, Data) == HAL_OK);
}

bool RollerCAN_Port_AddFilter(uint8_t NodeId)
{
	if(PortNextFilter >= hfdcan1.Init.ExtFiltersNbr)
	{
		return false;	// raise ExtFiltersNbr in CubeMX
	}
	if(RollerCAN_Port_ConfigFilter(PortNextFilter, NodeId) == false)
	{
		return false;
	}
	PortNextFilter++;
	return true;
}

void RollerCAN_Port_Process(void)
{
	uint32_t now = HAL_GetTick();

	// M_CAN has no automatic bus-off recovery: clearing CCCR.INIT starts it
	if(PortBusOff == true)
	{
		PortBusOff = false;
		CLEAR_BIT(hfdcan1.Instance->CCCR, FDCAN_CCCR_INIT);
	}

	// with auto retransmission a frame nobody ACKs is sent forever and the FIFO stays full
	if(HAL_FDCAN_GetTxFifoFreeLevel(&hfdcan1) == 0U)
	{
		if(PortTxFull == false)
		{
			PortTxFull = true;
			PortTxFullTick = now;
		}
		if((now - PortTxFullTick) >= ROLLERCAN_PORT_TX_STUCK_MS)
		{
			// TX FIFO uses TX buffers 0..N-1 (no dedicated TX buffers configured)
			(void)HAL_FDCAN_AbortTxRequest(&hfdcan1, (1UL << hfdcan1.Init.TxFifoQueueElmtsNbr) - 1UL);
			PortErrorCount++;
			PortTxFull = false;
		}
	}
	else
	{
		PortTxFull = false;
	}
}

uint32_t RollerCAN_Port_GetErrorCount(void)
{
	return PortErrorCount;
}

void HAL_FDCAN_RxFifo0Callback(FDCAN_HandleTypeDef* hfdcan, uint32_t RxFifo0ITs)
{
	FDCAN_RxHeaderTypeDef rxHeader = {0};
	uint8_t rxData[8] = {0};

	if(hfdcan != &hfdcan1 || (RxFifo0ITs & FDCAN_IT_RX_FIFO0_NEW_MESSAGE) == 0U)
	{
		return;
	}

	// empty the whole FIFO: several frames can wait when the interrupt comes
	while(HAL_FDCAN_GetRxFifoFillLevel(hfdcan, FDCAN_RX_FIFO0) > 0U)
	{
		if(HAL_FDCAN_GetRxMessage(hfdcan, FDCAN_RX_FIFO0, &rxHeader, rxData) != HAL_OK)
		{
			PortErrorCount++;	// count only, never Error_Handler() in an interrupt
			return;
		}
		if(rxHeader.IdType != FDCAN_EXTENDED_ID || rxHeader.DataLength != FDCAN_DLC_BYTES_8)
		{
			continue;
		}
		for(uint8_t i = 0; i < PortDeviceCount; i++)
		{
			if(RollerCAN_ReadFrame(PortDevices[i], rxHeader.Identifier, rxData) == true)
			{
				break;
			}
		}
	}
}

void HAL_FDCAN_ErrorStatusCallback(FDCAN_HandleTypeDef* hfdcan, uint32_t ErrorStatusITs)
{
	if(hfdcan != &hfdcan1)
	{
		return;
	}
	// the interrupt comes on entering and on leaving bus-off: check the actual state
	if((ErrorStatusITs & FDCAN_IT_BUS_OFF) != 0U && (hfdcan->Instance->PSR & FDCAN_PSR_BO) != 0U)
	{
		PortBusOff = true;	// recovery in RollerCAN_Port_Process(), never wait here
		PortErrorCount++;
	}
}

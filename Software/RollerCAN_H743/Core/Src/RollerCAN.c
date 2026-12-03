/*
 * RollerCAN.c
 *
 *  Created on: Mar 10, 2026
 *      Author: nicni
 */
#include "RollerCAN.h"
#include "RollerCAN_Def.h"
#include "main.h"
#include <string.h>

// Role of NodeId and Option depends on the frame type, see RollerCAN_ReadFrame().
typedef union
{
	struct
	{
		uint32_t NodeId : 8;	// bits 0-7
		uint32_t Option : 8;	// bits 8-15
		uint32_t CmdPara : 8;	// bits 16-23
		uint32_t CmdId : 5;	// bits 24-28
	} __attribute__((packed));
	uint32_t Raw;
}RollerCAN_ID_t;

typedef union
{
	struct
	{
		uint16_t Index;	// bytes 0-1
		uint16_t Reserved;	// bytes 2-3
		int32_t Value;	// bytes 4-7, little-endian
	} __attribute__((packed));
	uint8_t Raw[8];
}RollerCAN_Data_t;

// Protocol index of every cached parameter.
static const uint16_t RollerCAN_ParamIndex[ROLLERCAN_PARAM_COUNT] =
{
	[ROLLERCAN_PARAM_ACTUAL_SPEED] = ROLLERCAN_ACTUAL_SPEED,
	[ROLLERCAN_PARAM_ACTUAL_POSITION] = ROLLERCAN_ACTUAL_POSITION,
	[ROLLERCAN_PARAM_ACTUAL_CURRENT] = ROLLERCAN_ACTUAL_CURRENT,
	[ROLLERCAN_PARAM_INPUT_VOLTAGE] = ROLLERCAN_INPUT_VOLTAGE,
	[ROLLERCAN_PARAM_TEMP] = ROLLERCAN_TEMP,
	[ROLLERCAN_PARAM_ENCODER] = ROLLERCAN_ENCODER,
	[ROLLERCAN_PARAM_SPEED] = ROLLERCAN_SPEED,
	[ROLLERCAN_PARAM_SPEED_CURRENT] = ROLLERCAN_SPEED_CURRENT,
	[ROLLERCAN_PARAM_SPEED_KP] = ROLLERCAN_SPEED_KP,
	[ROLLERCAN_PARAM_SPEED_KI] = ROLLERCAN_SPEED_KI,
	[ROLLERCAN_PARAM_SPEED_KD] = ROLLERCAN_SPEED_KD,
	[ROLLERCAN_PARAM_POSITION] = ROLLERCAN_POSITION,
	[ROLLERCAN_PARAM_POSITION_CURRENT] = ROLLERCAN_POSITION_CURRENT,
	[ROLLERCAN_PARAM_POSITION_KP] = ROLLERCAN_POSITION_KP,
	[ROLLERCAN_PARAM_POSITION_KI] = ROLLERCAN_POSITION_KI,
	[ROLLERCAN_PARAM_POSITION_KD] = ROLLERCAN_POSITION_KD,
	[ROLLERCAN_PARAM_CURRENT] = ROLLERCAN_CURRENT,
	[ROLLERCAN_PARAM_MODE] = ROLLERCAN_MODE,
	[ROLLERCAN_PARAM_RGB_MODE] = ROLLERCAN_RGB_MODE,
	[ROLLERCAN_PARAM_RGB_COLOR] = ROLLERCAN_RGB_COLOR,
	[ROLLERCAN_PARAM_RGB_BRIGHTNESS] = ROLLERCAN_RGB_BRIGHTNESS,
};

// --- Frames ---

static RollerCAN_Status RollerCAN_SendFrame(RollerCAN_t* R, uint8_t CmdId, uint8_t NodeId, uint16_t Index, int32_t Value)
{
	RollerCAN_ID_t id = {0};
	RollerCAN_Data_t txData = {0};	// TX buffer on the stack, never shared with RX

	id.CmdId = CmdId & 0x1FU;
	id.Option = ROLLERCAN_HOST_ID;
	id.NodeId = NodeId;
	txData.Index = Index;
	txData.Value = Value;

	if(R->SendCallback(id.Raw, txData.Raw) == false)
	{
		return ROLLERCAN_BUSY;	// TX FIFO full, caller retries in the next loop pass
	}
	return ROLLERCAN_OK;
}

static RollerCAN_Status RollerCAN_SendCommand(RollerCAN_t* R, uint8_t CmdId)
{
	if(R == NULL)
	{
		return ROLLERCAN_ERROR;
	}
	if(R->State != ROLLERCAN_STATE_READY)
	{
		R->LastError = ROLLERCAN_ERROR;
		return ROLLERCAN_ERROR;
	}
	return RollerCAN_SendFrame(R, CmdId, R->CanId, 0, 0);
}

static RollerCAN_Status RollerCAN_SetParameter(RollerCAN_t* R, uint16_t Index, int32_t Value)
{
	if(R == NULL)
	{
		return ROLLERCAN_ERROR;
	}
	if(R->State != ROLLERCAN_STATE_READY)
	{
		R->LastError = ROLLERCAN_ERROR;
		return ROLLERCAN_ERROR;
	}
	return RollerCAN_SendFrame(R, ROLLERCAN_WRITE_CMD, R->CanId, Index, Value);
}

static RollerCAN_Status RollerCAN_SendDiscovery(RollerCAN_t* R)
{
	return RollerCAN_SendFrame(R, ROLLERCAN_DISCOVERY_CMD, R->CanId, 0, 0);
}

// --- Conversions ---

// Rounds Value * Scale to the nearest raw value, clamped to int32_t.
static int32_t RollerCAN_ToRaw(float Value, float Scale)
{
	float raw = Value * Scale;

	if(raw >= 0.0f)
	{
		raw += 0.5f;
	}
	else
	{
		raw -= 0.5f;
	}
	if(raw > 2147483520.0f)	// largest float below 2^31
	{
		raw = 2147483520.0f;
	}
	if(raw < -2147483648.0f)
	{
		raw = -2147483648.0f;
	}
	return (int32_t)raw;
}

static bool RollerCAN_IsParam(RollerCAN_Param Param)
{
	return ((uint32_t)Param < (uint32_t)ROLLERCAN_PARAM_COUNT);
}

static bool RollerCAN_FindParam(uint16_t Index, RollerCAN_Param* Param)
{
	for(uint32_t i = 0; i < (uint32_t)ROLLERCAN_PARAM_COUNT; i++)
	{
		if(RollerCAN_ParamIndex[i] == Index)
		{
			*Param = (RollerCAN_Param)i;
			return true;
		}
	}
	return false;
}

// Returns the cached raw value and clears its flag first: a value arriving now sets it again.
static int32_t RollerCAN_TakeRaw(RollerCAN_t* R, RollerCAN_Param Param)
{
	R->Updated[Param] = false;
	return R->Value[Param];
}

static float RollerCAN_GetScaled(RollerCAN_t* R, RollerCAN_Param Param, float Scale)
{
	if(R == NULL)
	{
		return 0.0f;
	}
	return (float)RollerCAN_TakeRaw(R, Param) / Scale;
}

static RollerCAN_Status RollerCAN_SetCurrentLimited(RollerCAN_t* R, uint16_t Index, float Current, float Min)
{
	if(Current < Min || Current > ROLLERCAN_CURRENT_MAX_MA)
	{
		if(R != NULL)
		{
			R->LastError = ROLLERCAN_ERROR;
		}
		return ROLLERCAN_ERROR;
	}
	return RollerCAN_SetParameter(R, Index, RollerCAN_ToRaw(Current, ROLLERCAN_SCALE_CURRENT));
}

static RollerCAN_Status RollerCAN_SetGain(RollerCAN_t* R, uint16_t Index, float Gain, float Scale)
{
	if(Gain < 0.0f)	// protocol: gains are unsigned
	{
		if(R != NULL)
		{
			R->LastError = ROLLERCAN_ERROR;
		}
		return ROLLERCAN_ERROR;
	}
	return RollerCAN_SetParameter(R, Index, RollerCAN_ToRaw(Gain, Scale));
}

// --- Polling ---

// Sends at most one due poll request. BUSY simply waits for the next call.
static void RollerCAN_PollNext(RollerCAN_t* R, uint32_t Now)
{
	for(uint32_t i = 0; i < (uint32_t)ROLLERCAN_PARAM_COUNT; i++)
	{
		uint32_t p = (R->PollNext + i) % (uint32_t)ROLLERCAN_PARAM_COUNT;

		if(R->PollPeriodMs[p] == 0U)
		{
			continue;
		}
		if((Now - R->PollTick[p]) >= R->PollPeriodMs[p])
		{
			if(RollerCAN_Request(R, (RollerCAN_Param)p) == ROLLERCAN_OK)
			{
				R->PollTick[p] = Now;
				R->PollNext = (uint8_t)((p + 1U) % (uint32_t)ROLLERCAN_PARAM_COUNT);
			}
			return;
		}
	}
}

// --- Setup and processing ---

RollerCAN_Status RollerCAN_Init(RollerCAN_t* R, uint8_t CanId, RollerCAN_SendCallback SendCallback, RollerCAN_FilterCallback FilterCallback)
{
	if(R == NULL || SendCallback == NULL || FilterCallback == NULL)
	{
		return ROLLERCAN_ERROR;
	}
	if(CanId == ROLLERCAN_BROADCAST_ID || CanId == ROLLERCAN_HOST_ID)
	{
		return ROLLERCAN_ERROR;	// reserved IDs, replies could not be told apart
	}

	*R = (RollerCAN_t){0};
	R->CanId = CanId;
	R->SendCallback = SendCallback;
	R->FilterCallback = FilterCallback;
	R->State = ROLLERCAN_STATE_DISCOVERY;
	R->PendingParam = ROLLERCAN_PARAM_COUNT;

	if(R->FilterCallback(CanId) == false)
	{
		return ROLLERCAN_ERROR;
	}

	// BUSY is fine here: RollerCAN_Process() repeats discovery until the motor answers
	(void)RollerCAN_SendDiscovery(R);
	R->DiscoveryTick = HAL_GetTick();
	return ROLLERCAN_OK;
}

void RollerCAN_Process(RollerCAN_t* R)
{
	uint32_t now;

	if(R == NULL)
	{
		return;
	}
	now = HAL_GetTick();

	if(R->State == ROLLERCAN_STATE_DISCOVERY)
	{
		if(R->Discovered == true)
		{
			R->State = ROLLERCAN_STATE_READY;
			R->TimeoutCount = 0;
			R->RequestPending = false;
			return;
		}
		if((now - R->DiscoveryTick) >= ROLLERCAN_DISCOVERY_PERIOD_MS)
		{
			R->DiscoveryTick = now;
			(void)RollerCAN_SendDiscovery(R);
		}
		return;
	}

	if(R->RequestPending == true && (now - R->PendingTick) >= ROLLERCAN_REPLY_TIMEOUT_MS)
	{
		R->RequestPending = false;
		R->LastError = ROLLERCAN_TIMEOUT;
		R->ErrorCount++;
		R->TimeoutCount++;

		if(R->TimeoutCount >= ROLLERCAN_OFFLINE_TIMEOUTS)
		{
			// motor lost (power, cable): find it again, the application configures it again
			R->State = ROLLERCAN_STATE_DISCOVERY;
			R->Discovered = false;
			R->DiscoveryTick = now - ROLLERCAN_DISCOVERY_PERIOD_MS;
			return;
		}
	}

	if(R->RequestPending == false)
	{
		RollerCAN_PollNext(R, now);
	}
}

bool RollerCAN_ReadFrame(RollerCAN_t* R, uint32_t Identifier, const uint8_t* Data)
{
	RollerCAN_ID_t id = {0};
	RollerCAN_Data_t rxData = {0};
	RollerCAN_Param param = ROLLERCAN_PARAM_COUNT;

	if(R == NULL || Data == NULL)
	{
		return false;
	}
	id.Raw = Identifier;

	// discovery reply: motor ID in bits 8-15, broadcast ID in bits 0-7
	if(id.CmdId == ROLLERCAN_DISCOVERY_CMD && id.NodeId == ROLLERCAN_BROADCAST_ID)
	{
		if(id.Option != R->CanId)
		{
			return false;
		}
		R->Discovered = true;
		return true;
	}

	// status reply (also the answer to every write): motor ID in bits 8-15, host ID in bits 0-7
	if(id.CmdId == ROLLERCAN_STATUS_CMD && id.NodeId == ROLLERCAN_HOST_ID)
	{
		if(id.Option != R->CanId)
		{
			return false;
		}
		R->StatusState = (uint8_t)(id.CmdPara >> ROLLERCAN_STATUS_STATE_SHIFT);
		R->StatusMode = (uint8_t)((id.CmdPara >> ROLLERCAN_STATUS_MODE_SHIFT) & ROLLERCAN_STATUS_MODE_MASK);
		R->Faults = (uint8_t)(id.CmdPara & ROLLERCAN_STATUS_FAULT_MASK);
		R->StatusUpdated = true;
		R->TimeoutCount = 0;
		return true;
	}

	// read reply: host ID in bits 8-15, motor ID in bits 0-7
	if(id.CmdId != ROLLERCAN_READ_CMD || id.NodeId != R->CanId)
	{
		return false;
	}
	memcpy(rxData.Raw, Data, sizeof(rxData.Raw));
	R->TimeoutCount = 0;

	if(RollerCAN_FindParam(rxData.Index, &param) == false)
	{
		return true;	// our motor, but not a cached parameter
	}
	R->Value[param] = rxData.Value;
	R->Updated[param] = true;
	if(R->RequestPending == true && R->PendingParam == param)
	{
		R->RequestPending = false;
	}
	return true;
}

bool RollerCAN_IsReady(RollerCAN_t* R)
{
	if(R == NULL)
	{
		return false;
	}
	return (R->State == ROLLERCAN_STATE_READY);
}

// --- Reading ---

RollerCAN_Status RollerCAN_Request(RollerCAN_t* R, RollerCAN_Param Param)
{
	RollerCAN_Status status;

	if(R == NULL || RollerCAN_IsParam(Param) == false)
	{
		return ROLLERCAN_ERROR;
	}
	if(R->State != ROLLERCAN_STATE_READY)
	{
		R->LastError = ROLLERCAN_ERROR;
		return ROLLERCAN_ERROR;
	}
	if(R->RequestPending == true)
	{
		return ROLLERCAN_BUSY;
	}

	// mark as pending before sending: the reply may come before the send call returns
	R->PendingParam = Param;
	R->PendingTick = HAL_GetTick();
	R->RequestPending = true;

	status = RollerCAN_SendFrame(R, ROLLERCAN_READ_CMD, R->CanId, RollerCAN_ParamIndex[Param], 0);
	if(status != ROLLERCAN_OK)
	{
		R->RequestPending = false;
	}
	return status;
}

RollerCAN_Status RollerCAN_SetPoll(RollerCAN_t* R, RollerCAN_Param Param, uint16_t PeriodMs)
{
	if(R == NULL || RollerCAN_IsParam(Param) == false)
	{
		return ROLLERCAN_ERROR;
	}
	R->PollPeriodMs[Param] = PeriodMs;
	R->PollTick[Param] = HAL_GetTick() - PeriodMs;	// first read on the next Process call
	return ROLLERCAN_OK;
}

bool RollerCAN_IsUpdated(RollerCAN_t* R, RollerCAN_Param Param)
{
	if(R == NULL || RollerCAN_IsParam(Param) == false)
	{
		return false;
	}
	return R->Updated[Param];
}

RollerCAN_Status RollerCAN_RequestStatus(RollerCAN_t* R)
{
	return RollerCAN_SendCommand(R, ROLLERCAN_STATUS_CMD);
}

uint8_t RollerCAN_GetFaults(RollerCAN_t* R)
{
	if(R == NULL)
	{
		return 0;
	}
	R->StatusUpdated = false;
	return R->Faults;
}

float RollerCAN_GetActualSpeed(RollerCAN_t* R)
{
	return RollerCAN_GetScaled(R, ROLLERCAN_PARAM_ACTUAL_SPEED, ROLLERCAN_SCALE_SPEED);
}

float RollerCAN_GetActualPosition(RollerCAN_t* R)
{
	return RollerCAN_GetScaled(R, ROLLERCAN_PARAM_ACTUAL_POSITION, ROLLERCAN_SCALE_POSITION);
}

float RollerCAN_GetActualCurrent(RollerCAN_t* R)
{
	return RollerCAN_GetScaled(R, ROLLERCAN_PARAM_ACTUAL_CURRENT, ROLLERCAN_SCALE_CURRENT);
}

float RollerCAN_GetInputVoltage(RollerCAN_t* R)
{
	return RollerCAN_GetScaled(R, ROLLERCAN_PARAM_INPUT_VOLTAGE, ROLLERCAN_SCALE_VOLTAGE);
}

float RollerCAN_GetTemp(RollerCAN_t* R)
{
	return RollerCAN_GetScaled(R, ROLLERCAN_PARAM_TEMP, ROLLERCAN_SCALE_TEMP);
}

int32_t RollerCAN_GetEncoder(RollerCAN_t* R)
{
	if(R == NULL)
	{
		return 0;
	}
	return RollerCAN_TakeRaw(R, ROLLERCAN_PARAM_ENCODER);
}

float RollerCAN_GetSpeedMotor(RollerCAN_t* R)
{
	return RollerCAN_GetScaled(R, ROLLERCAN_PARAM_SPEED, ROLLERCAN_SCALE_SPEED);
}

float RollerCAN_GetSpeedCurrent(RollerCAN_t* R)
{
	return RollerCAN_GetScaled(R, ROLLERCAN_PARAM_SPEED_CURRENT, ROLLERCAN_SCALE_CURRENT);
}

float RollerCAN_GetSpeed_kP(RollerCAN_t* R)
{
	return RollerCAN_GetScaled(R, ROLLERCAN_PARAM_SPEED_KP, ROLLERCAN_SCALE_KP_KD);
}

float RollerCAN_GetSpeed_kI(RollerCAN_t* R)
{
	return RollerCAN_GetScaled(R, ROLLERCAN_PARAM_SPEED_KI, ROLLERCAN_SCALE_KI);
}

float RollerCAN_GetSpeed_kD(RollerCAN_t* R)
{
	return RollerCAN_GetScaled(R, ROLLERCAN_PARAM_SPEED_KD, ROLLERCAN_SCALE_KP_KD);
}

float RollerCAN_GetPositionMotor(RollerCAN_t* R)
{
	return RollerCAN_GetScaled(R, ROLLERCAN_PARAM_POSITION, ROLLERCAN_SCALE_POSITION);
}

float RollerCAN_GetPositionCurrent(RollerCAN_t* R)
{
	return RollerCAN_GetScaled(R, ROLLERCAN_PARAM_POSITION_CURRENT, ROLLERCAN_SCALE_CURRENT);
}

float RollerCAN_GetPosition_kP(RollerCAN_t* R)
{
	return RollerCAN_GetScaled(R, ROLLERCAN_PARAM_POSITION_KP, ROLLERCAN_SCALE_KP_KD);
}

float RollerCAN_GetPosition_kI(RollerCAN_t* R)
{
	return RollerCAN_GetScaled(R, ROLLERCAN_PARAM_POSITION_KI, ROLLERCAN_SCALE_KI);
}

float RollerCAN_GetPosition_kD(RollerCAN_t* R)
{
	return RollerCAN_GetScaled(R, ROLLERCAN_PARAM_POSITION_KD, ROLLERCAN_SCALE_KP_KD);
}

float RollerCAN_GetCurrent(RollerCAN_t* R)
{
	return RollerCAN_GetScaled(R, ROLLERCAN_PARAM_CURRENT, ROLLERCAN_SCALE_CURRENT);
}

RollerCAN_Mode RollerCAN_GetMode(RollerCAN_t* R)
{
	if(R == NULL)
	{
		return ROLLERCAN_MODE_SPEED;
	}
	return (RollerCAN_Mode)RollerCAN_TakeRaw(R, ROLLERCAN_PARAM_MODE);
}

uint8_t RollerCAN_GetMode_RGB(RollerCAN_t* R)
{
	if(R == NULL)
	{
		return 0;
	}
	return (uint8_t)(RollerCAN_TakeRaw(R, ROLLERCAN_PARAM_RGB_MODE) & 0xFF);
}

RollerCAN_Status RollerCAN_GetColorLED(RollerCAN_t* R, uint8_t* Red, uint8_t* Green, uint8_t* Blue)
{
	int32_t raw;

	if(R == NULL || Red == NULL || Green == NULL || Blue == NULL)
	{
		return ROLLERCAN_ERROR;
	}
	raw = RollerCAN_TakeRaw(R, ROLLERCAN_PARAM_RGB_COLOR);	// bytes 4-6: R, G, B
	*Red = (uint8_t)(raw & 0xFF);
	*Green = (uint8_t)((raw >> 8) & 0xFF);
	*Blue = (uint8_t)((raw >> 16) & 0xFF);
	return ROLLERCAN_OK;
}

uint8_t RollerCAN_GetBrightnessLED(RollerCAN_t* R)
{
	if(R == NULL)
	{
		return 0;
	}
	return (uint8_t)(RollerCAN_TakeRaw(R, ROLLERCAN_PARAM_RGB_BRIGHTNESS) & 0xFF);
}

// --- Commands and settings ---

RollerCAN_Status RollerCAN_OnOff(RollerCAN_t* R, bool OnOff)
{
	if(OnOff == true)
	{
		return RollerCAN_SendCommand(R, ROLLERCAN_ON);
	}
	else
	{
		return RollerCAN_SendCommand(R, ROLLERCAN_OFF);
	}
}

RollerCAN_Status RollerCAN_StartStop(RollerCAN_t* R, bool OnOff)
{
	int32_t value = 0;

	if(OnOff == true)
	{
		value = 1;
	}
	return RollerCAN_SetParameter(R, ROLLERCAN_SWITCH_ON_OFF, value);
}

RollerCAN_Status RollerCAN_SetMode(RollerCAN_t* R, RollerCAN_Mode Mode)
{
	if(Mode < ROLLERCAN_MODE_SPEED || Mode > ROLLERCAN_MODE_ENCODER)
	{
		return ROLLERCAN_ERROR;
	}
	return RollerCAN_SetParameter(R, ROLLERCAN_MODE, (int32_t)Mode);
}

RollerCAN_Status RollerCAN_UnProtection(RollerCAN_t* R)
{
	return RollerCAN_SendCommand(R, ROLLERCAN_UNPROTECT);
}

RollerCAN_Status RollerCAN_OnOff_Protection(RollerCAN_t* R, bool OnOff)
{
	if(OnOff == true)
	{
		return RollerCAN_SendCommand(R, ROLLERCAN_PROTECTION_ON);
	}
	else
	{
		return RollerCAN_SendCommand(R, ROLLERCAN_PROTECTION_OFF);
	}
}

RollerCAN_Status RollerCAN_SaveParametersToFlash(RollerCAN_t* R)
{
	return RollerCAN_SendCommand(R, ROLLERCAN_FLASH);
}

// --- Speed mode ---

RollerCAN_Status RollerCAN_SetSpeedMotor(RollerCAN_t* R, float Speed)
{
	return RollerCAN_SetParameter(R, ROLLERCAN_SPEED, RollerCAN_ToRaw(Speed, ROLLERCAN_SCALE_SPEED));
}

RollerCAN_Status RollerCAN_SetSpeedCurrent(RollerCAN_t* R, float Current)
{
	return RollerCAN_SetCurrentLimited(R, ROLLERCAN_SPEED_CURRENT, Current, 0.0f);
}

RollerCAN_Status RollerCAN_SetSpeed_kP(RollerCAN_t* R, float Gain)
{
	return RollerCAN_SetGain(R, ROLLERCAN_SPEED_KP, Gain, ROLLERCAN_SCALE_KP_KD);
}

RollerCAN_Status RollerCAN_SetSpeed_kI(RollerCAN_t* R, float Gain)
{
	return RollerCAN_SetGain(R, ROLLERCAN_SPEED_KI, Gain, ROLLERCAN_SCALE_KI);
}

RollerCAN_Status RollerCAN_SetSpeed_kD(RollerCAN_t* R, float Gain)
{
	return RollerCAN_SetGain(R, ROLLERCAN_SPEED_KD, Gain, ROLLERCAN_SCALE_KP_KD);
}

// --- Position mode ---

RollerCAN_Status RollerCAN_SetPositionMotor(RollerCAN_t* R, float Position)
{
	return RollerCAN_SetParameter(R, ROLLERCAN_POSITION, RollerCAN_ToRaw(Position, ROLLERCAN_SCALE_POSITION));
}

RollerCAN_Status RollerCAN_SetPositionCurrent(RollerCAN_t* R, float Current)
{
	return RollerCAN_SetCurrentLimited(R, ROLLERCAN_POSITION_CURRENT, Current, 0.0f);
}

RollerCAN_Status RollerCAN_SetPosition_kP(RollerCAN_t* R, float Gain)
{
	return RollerCAN_SetGain(R, ROLLERCAN_POSITION_KP, Gain, ROLLERCAN_SCALE_KP_KD);
}

RollerCAN_Status RollerCAN_SetPosition_kI(RollerCAN_t* R, float Gain)
{
	return RollerCAN_SetGain(R, ROLLERCAN_POSITION_KI, Gain, ROLLERCAN_SCALE_KI);
}

RollerCAN_Status RollerCAN_SetPosition_kD(RollerCAN_t* R, float Gain)
{
	return RollerCAN_SetGain(R, ROLLERCAN_POSITION_KD, Gain, ROLLERCAN_SCALE_KP_KD);
}

// --- Current mode ---

RollerCAN_Status RollerCAN_SetCurrent(RollerCAN_t* R, float Current)
{
	return RollerCAN_SetCurrentLimited(R, ROLLERCAN_CURRENT, Current, -ROLLERCAN_CURRENT_MAX_MA);
}

// --- LED ---

RollerCAN_Status RollerCAN_SetMode_RGB(RollerCAN_t* R, bool UserMode)
{
	int32_t value = 0;

	if(UserMode == true)
	{
		value = 1;
	}
	return RollerCAN_SetParameter(R, ROLLERCAN_RGB_MODE, value);
}

RollerCAN_Status RollerCAN_SetColorLED(RollerCAN_t* R, uint8_t Red, uint8_t Green, uint8_t Blue)
{
	int32_t value = (int32_t)Red | ((int32_t)Green << 8) | ((int32_t)Blue << 16);	// bytes 4-6: R, G, B

	return RollerCAN_SetParameter(R, ROLLERCAN_RGB_COLOR, value);
}

RollerCAN_Status RollerCAN_SetBrightnessLED(RollerCAN_t* R, uint8_t Brightness)
{
	return RollerCAN_SetParameter(R, ROLLERCAN_RGB_BRIGHTNESS, (int32_t)Brightness);
}

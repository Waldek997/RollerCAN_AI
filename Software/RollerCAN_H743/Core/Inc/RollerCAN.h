/*
 * RollerCAN.h
 *
 *  Created on: Mar 10, 2026
 *      Author: nicni
 */

#ifndef INC_ROLLERCAN_H_
#define INC_ROLLERCAN_H_

#include <stdint.h>
#include <stdbool.h>

// --- Settings ---

#define ROLLERCAN_HOST_ID (0x00)	// ID of this controller, sent in bits 8-15 of requests
#define ROLLERCAN_BROADCAST_ID (0xFE)	// discovery replies carry it in bits 0-7
#define ROLLERCAN_DISCOVERY_PERIOD_MS (100)	// retry period while the motor does not answer
#define ROLLERCAN_REPLY_TIMEOUT_MS (20)	// max wait for a read reply
#define ROLLERCAN_OFFLINE_TIMEOUTS (5)	// consecutive timeouts before the motor is treated as lost
#define ROLLERCAN_CURRENT_MAX_MA (1200.0f)	// protocol range of current settings [mA]

// --- Fault bits from the status frame ---

#define ROLLERCAN_FAULT_OVERVOLTAGE (0x01)
#define ROLLERCAN_FAULT_STALL (0x02)
#define ROLLERCAN_FAULT_POSITION_RANGE (0x04)

typedef enum
{
	ROLLERCAN_OK = 0,
	ROLLERCAN_ERROR,
	ROLLERCAN_BUSY,
	ROLLERCAN_TIMEOUT
}RollerCAN_Status;

typedef enum
{
	ROLLERCAN_MODE_SPEED = 1,
	ROLLERCAN_MODE_POSITION,
	ROLLERCAN_MODE_CURRENT,
	ROLLERCAN_MODE_ENCODER
}RollerCAN_Mode;

typedef enum
{
	ROLLERCAN_STATE_DISCOVERY = 0,	// waiting for the motor to answer
	ROLLERCAN_STATE_READY
}RollerCAN_State;

// Readable parameters. Each one has its own cached value and update flag.
typedef enum
{
	ROLLERCAN_PARAM_ACTUAL_SPEED = 0,
	ROLLERCAN_PARAM_ACTUAL_POSITION,
	ROLLERCAN_PARAM_ACTUAL_CURRENT,
	ROLLERCAN_PARAM_INPUT_VOLTAGE,
	ROLLERCAN_PARAM_TEMP,
	ROLLERCAN_PARAM_ENCODER,
	ROLLERCAN_PARAM_SPEED,
	ROLLERCAN_PARAM_SPEED_CURRENT,
	ROLLERCAN_PARAM_SPEED_KP,
	ROLLERCAN_PARAM_SPEED_KI,
	ROLLERCAN_PARAM_SPEED_KD,
	ROLLERCAN_PARAM_POSITION,
	ROLLERCAN_PARAM_POSITION_CURRENT,
	ROLLERCAN_PARAM_POSITION_KP,
	ROLLERCAN_PARAM_POSITION_KI,
	ROLLERCAN_PARAM_POSITION_KD,
	ROLLERCAN_PARAM_CURRENT,
	ROLLERCAN_PARAM_MODE,
	ROLLERCAN_PARAM_RGB_MODE,
	ROLLERCAN_PARAM_RGB_COLOR,
	ROLLERCAN_PARAM_RGB_BRIGHTNESS,
	ROLLERCAN_PARAM_COUNT
}RollerCAN_Param;

typedef bool (*RollerCAN_SendCallback)(uint32_t Id, const uint8_t* Data);	// true = frame queued
typedef bool (*RollerCAN_FilterCallback)(uint8_t NodeId);	// true = HW filter added

typedef struct
{
	uint8_t CanId;
	RollerCAN_State State;
	RollerCAN_SendCallback SendCallback;
	RollerCAN_FilterCallback FilterCallback;

	// written in the CAN RX interrupt
	volatile int32_t Value[ROLLERCAN_PARAM_COUNT];	// raw protocol values
	volatile bool Updated[ROLLERCAN_PARAM_COUNT];
	volatile bool Discovered;
	volatile bool RequestPending;	// also cleared by the reply
	volatile RollerCAN_Param PendingParam;	// read in the interrupt
	volatile uint8_t TimeoutCount;	// reset by every frame from the motor
	volatile uint8_t StatusState;
	volatile uint8_t StatusMode;
	volatile uint8_t Faults;
	volatile bool StatusUpdated;

	// main loop only
	uint32_t PendingTick;
	uint32_t DiscoveryTick;
	uint16_t PollPeriodMs[ROLLERCAN_PARAM_COUNT];
	uint32_t PollTick[ROLLERCAN_PARAM_COUNT];
	uint8_t PollNext;

	RollerCAN_Status LastError;
	uint32_t ErrorCount;
}RollerCAN_t;

// --- Setup and processing ---

// Sets up the handle, adds the HW filter and sends discovery. Never waits for the reply.
RollerCAN_Status RollerCAN_Init(RollerCAN_t* R, uint8_t CanId, RollerCAN_SendCallback SendCallback, RollerCAN_FilterCallback FilterCallback);
// Call in every main loop pass: discovery, reply timeouts, polling.
void RollerCAN_Process(RollerCAN_t* R);
// Call from the CAN RX interrupt for every received frame. Returns true when the frame belongs to this motor.
bool RollerCAN_ReadFrame(RollerCAN_t* R, uint32_t Identifier, const uint8_t* Data);
// Returns true when the motor answered discovery and is not lost.
bool RollerCAN_IsReady(RollerCAN_t* R);

// --- Reading: request now, get later ---

// Sends a read request for one parameter. BUSY when a request is pending or the TX FIFO is full.
RollerCAN_Status RollerCAN_Request(RollerCAN_t* R, RollerCAN_Param Param);
// Reads Param automatically every PeriodMs [ms] in RollerCAN_Process(). 0 turns it off.
RollerCAN_Status RollerCAN_SetPoll(RollerCAN_t* R, RollerCAN_Param Param, uint16_t PeriodMs);
// Returns true when a new value of Param arrived since its last Get.
bool RollerCAN_IsUpdated(RollerCAN_t* R, RollerCAN_Param Param);
// Asks for a status frame (state, mode, faults).
RollerCAN_Status RollerCAN_RequestStatus(RollerCAN_t* R);
// Returns fault bits (ROLLERCAN_FAULT_...) from the last status frame.
uint8_t RollerCAN_GetFaults(RollerCAN_t* R);

// Actual speed [rpm].
float RollerCAN_GetActualSpeed(RollerCAN_t* R);
// Actual position [deg].
float RollerCAN_GetActualPosition(RollerCAN_t* R);
// Actual current [mA].
float RollerCAN_GetActualCurrent(RollerCAN_t* R);
// Input voltage [V].
float RollerCAN_GetInputVoltage(RollerCAN_t* R);
// MCU temperature [deg C].
float RollerCAN_GetTemp(RollerCAN_t* R);
// Encoder counter [counts], encoder mode only.
int32_t RollerCAN_GetEncoder(RollerCAN_t* R);
// Target speed [rpm].
float RollerCAN_GetSpeedMotor(RollerCAN_t* R);
// Max current in speed mode [mA].
float RollerCAN_GetSpeedCurrent(RollerCAN_t* R);
// Speed loop gains.
float RollerCAN_GetSpeed_kP(RollerCAN_t* R);
float RollerCAN_GetSpeed_kI(RollerCAN_t* R);
float RollerCAN_GetSpeed_kD(RollerCAN_t* R);
// Target position [deg].
float RollerCAN_GetPositionMotor(RollerCAN_t* R);
// Max current in position mode [mA].
float RollerCAN_GetPositionCurrent(RollerCAN_t* R);
// Position loop gains.
float RollerCAN_GetPosition_kP(RollerCAN_t* R);
float RollerCAN_GetPosition_kI(RollerCAN_t* R);
float RollerCAN_GetPosition_kD(RollerCAN_t* R);
// Target current in current mode [mA].
float RollerCAN_GetCurrent(RollerCAN_t* R);
// Control mode.
RollerCAN_Mode RollerCAN_GetMode(RollerCAN_t* R);
// LED mode: 0 system, 1 user.
uint8_t RollerCAN_GetMode_RGB(RollerCAN_t* R);
// LED color [0-255 each].
RollerCAN_Status RollerCAN_GetColorLED(RollerCAN_t* R, uint8_t* Red, uint8_t* Green, uint8_t* Blue);
// LED brightness.
uint8_t RollerCAN_GetBrightnessLED(RollerCAN_t* R);

// --- Commands and settings (one frame each, never wait) ---

// Turns the motor output on or off.
RollerCAN_Status RollerCAN_OnOff(RollerCAN_t* R, bool OnOff);
// Writes index 0x7004 (switch). Not confirmed for the Lite version.
RollerCAN_Status RollerCAN_StartStop(RollerCAN_t* R, bool OnOff);
// Sets the control mode. Call it yourself before using a mode, no function changes it silently.
RollerCAN_Status RollerCAN_SetMode(RollerCAN_t* R, RollerCAN_Mode Mode);
// Clears the stall protection.
RollerCAN_Status RollerCAN_UnProtection(RollerCAN_t* R);
// Turns the stall protection on or off.
RollerCAN_Status RollerCAN_OnOff_Protection(RollerCAN_t* R, bool OnOff);
// Saves the parameters to the motor flash (settings are lost at power-off otherwise).
RollerCAN_Status RollerCAN_SaveParametersToFlash(RollerCAN_t* R);

// Target speed [rpm].
RollerCAN_Status RollerCAN_SetSpeedMotor(RollerCAN_t* R, float Speed);
// Max current in speed mode [mA], 0-1200.
RollerCAN_Status RollerCAN_SetSpeedCurrent(RollerCAN_t* R, float Current);
// Speed loop gains, >= 0.
RollerCAN_Status RollerCAN_SetSpeed_kP(RollerCAN_t* R, float Gain);
RollerCAN_Status RollerCAN_SetSpeed_kI(RollerCAN_t* R, float Gain);
RollerCAN_Status RollerCAN_SetSpeed_kD(RollerCAN_t* R, float Gain);

// Target position [deg].
RollerCAN_Status RollerCAN_SetPositionMotor(RollerCAN_t* R, float Position);
// Max current in position mode [mA], 0-1200.
RollerCAN_Status RollerCAN_SetPositionCurrent(RollerCAN_t* R, float Current);
// Position loop gains, >= 0.
RollerCAN_Status RollerCAN_SetPosition_kP(RollerCAN_t* R, float Gain);
RollerCAN_Status RollerCAN_SetPosition_kI(RollerCAN_t* R, float Gain);
RollerCAN_Status RollerCAN_SetPosition_kD(RollerCAN_t* R, float Gain);

// Target current in current mode [mA], -1200 to 1200.
RollerCAN_Status RollerCAN_SetCurrent(RollerCAN_t* R, float Current);

// LED mode: false system, true user (needed before color and brightness).
RollerCAN_Status RollerCAN_SetMode_RGB(RollerCAN_t* R, bool UserMode);
// LED color [0-255 each].
RollerCAN_Status RollerCAN_SetColorLED(RollerCAN_t* R, uint8_t Red, uint8_t Green, uint8_t Blue);
// LED brightness.
RollerCAN_Status RollerCAN_SetBrightnessLED(RollerCAN_t* R, uint8_t Brightness);

#endif /* INC_ROLLERCAN_H_ */

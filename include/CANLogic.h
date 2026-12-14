#pragma once
#include <CANLibrary.h>
#include <CanObj/CanBlockInfo.hpp>
#include <CanObj/CanBlockCfg.hpp>
#include <CanObj/CanCtrlParam.hpp>
#include <CanObj/CanInfoParamPtr.hpp>
#include <CanObj/CanStreamObj.hpp>
#include "CANFunc.h"
#include <DrakePinD.hpp>

extern CAN_HandleTypeDef hcan;
extern bool HAL_CAN_Send(can_object_id_t id, uint8_t *data, uint8_t length);

namespace CANLib
{
	static constexpr uint8_t CFG_CANObjectsCount = 6;
	
	DrakePinD can_rs({GPIOA, GPIO_PIN_15}, DrakePin::OutputOpenDrain, DrakePin::High);
	
	CANManager<CFG_CANObjectsCount> can_manager(&HAL_CAN_Send, &HAL_GetTick, &OnInterruptCtrl);
	
	CanBlockInfo obj_block_info(OnStaticInfoReq, OnDynamicInfoReq);
	CanBlockCfg obj_block_cfg(OnCfgSaveReset, block_cfg_table, block_cfg_table_count);

	CanCtrlParam<uint8_t> obj_suspension_mode(Suspension::ChangeMode, Suspension::GetMode);
	CanCtrlParam<uint8_t> obj_suspension_value(Suspension::ChangeValue, Suspension::GetValue);
	CanInfoParamPtr<uint16_t> obj_suspension_pressure(500, &Suspension::pressure_value);
	
	CanStreamObj<int8_t, 16> obj_temperature(OneWireTSensor::NO_VALID_TEMP8);

	void CAN_Enable()
	{
		HAL_CAN_ActivateNotification(&hcan, CAN_IT_RX_FIFO0_MSG_PENDING | CAN_IT_ERROR | CAN_IT_BUSOFF | CAN_IT_LAST_ERROR_CODE);
		HAL_CAN_Start(&hcan);
		
		can_rs.Off();
		
		return;
	}
	
	void CAN_Disable()
	{
		HAL_CAN_DeactivateNotification(&hcan, CAN_IT_RX_FIFO0_MSG_PENDING | CAN_IT_ERROR | CAN_IT_BUSOFF | CAN_IT_LAST_ERROR_CODE);
		HAL_CAN_Stop(&hcan);
		
		can_rs.On();
		
		return;
	}
	
	inline void Setup()
	{
		can_rs.Init();

		uint16_t CAN_BASE_ID = 0x0240;

		can_manager.AddObject(CAN_BASE_ID +  0, obj_block_info);
		can_manager.AddObject(CAN_BASE_ID +  1, obj_block_cfg);
		can_manager.AddObject(CAN_BASE_ID +  4, obj_suspension_mode);
		can_manager.AddObject(CAN_BASE_ID +  5, obj_suspension_value);
		can_manager.AddObject(CAN_BASE_ID +  6, obj_suspension_pressure);
		can_manager.AddObject(CAN_BASE_ID +  7, obj_temperature);
		
		CAN_Enable();
		
		return;
	}

	inline void Loop(uint32_t &current_time)
	{
		can_manager.Processing();
		
		current_time = HAL_GetTick();
		return;
	}
}

ICanBlockInfo &ICanBlockInfoObj = CANLib::obj_block_info;
ICanStream &ICanStreamTempObj = CANLib::obj_temperature;

#pragma once
#include <inttypes.h>
#include <CUtils.h>

extern CAN_HandleTypeDef hcan;

namespace CANLib
{

	void OnInterruptCtrl(bool enable)
	{
		if(enable)
			__HAL_CAN_ENABLE_IT(&hcan, CAN_IT_TX_MAILBOX_EMPTY);
		else
			__HAL_CAN_DISABLE_IT(&hcan, CAN_IT_TX_MAILBOX_EMPTY);
	}

	void OnStaticInfoReq(CanBlockInfo::block_info_static_t &data)
	{
		data.hw_ver = About::board_ver;
		data.hw_type = About::board_type;
		data.can_ver = About::can_ver;
		data.sw_ver = About::soft_ver;
		memcpy(data.sn, About::sn, sizeof(data.sn));
		memcpy(data.features, (const uint8_t *)&About::features, sizeof(data.features));

		return;
	}

	void OnDynamicInfoReq(CanBlockInfo::block_info_dynamic_t &data)
	{
		data.uptime = HAL_GetTick();
		data.voltage = Analog::GetInsideVoltage();
		data.current = Analog::GetInsideCurrent();
		data.temperature = Analog::GetInsideTemperature();

		return;
	}

	static const CanBlockCfg::cfg_item_t block_cfg_table[] = 
	{
		{16, &Config::Obj().suspension.presets[0]},
		{17, &Config::Obj().suspension.presets[1]},
		{18, &Config::Obj().suspension.presets[2]},
		{19, &Config::Obj().suspension.compressor_max_run_ms},
		{20, &Config::Obj().suspension.sensor_zero_mv},
		{21, &Config::Obj().suspension.sensor_span_mv},
		{22, &Config::Obj().suspension.sensor_span_kpa},
	};
	
	static const CanBlockCfg::cmd_item_t block_cmd_table[] = 
	{
		{1, [](uint8_t cmd_id){ Config::Commit(); } },
	};

};

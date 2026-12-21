#pragma once
#include <CUtils.h>

namespace Suspension
{
	// Гистерезис давления, кПа.
	// Компрессор включается при давлении ниже (цель - HYST_PRESSURE),
	// спускной клапан при давлении выше (цель + HYST_PRESSURE).
	// Выходы выключаются при достижении цели.
	static constexpr uint16_t HYST_PRESSURE = 40;

	// Период основного цикла логики, мс
	static constexpr uint32_t TICK_TIME = 64;

	// Режим работы (значение в конфиге и по CAN):
	// 0 - выкл, 1..3 - выбор пресета (обновляет целевое давление),
	// 255 - ручное управление (цель задаётся вручную).
	// Значения последовательные, без битовых флагов.
	// При изменении количества пресетов поправить MODE_PRESET_*.
	enum mode_t : uint8_t
	{
		MODE_OFF = 0,
		MODE_PRESET_1 = 1,
		MODE_PRESET_2 = 2,
		MODE_PRESET_3 = 3,
		MODE_MANUAL = 255,
	};

	auto &CFG = Config::Obj().suspension;


	enum state_t : uint8_t
	{
		STATE_NONE = 0,
		STATE_COMPRESSOR_ON,
		STATE_DRAINVALVE_ON,
	};

	state_t state = STATE_NONE;

	// Время непрерывной работы компрессора, мс
	uint32_t compressor_run_ms = 0;

	// Усреднённое давление с датчика, кПа
	MovingAverage<uint16_t, uint32_t, 3> pressure_average;


	// Прочитать текущее давление с датчика, кПа
	uint16_t ReadPressure()
	{
		const uint16_t zero_mv = CFG.sensor_zero_mv;
		const uint16_t span_mv = CFG.sensor_span_mv;
		const uint16_t span_kpa = CFG.sensor_span_kpa;

		if(span_mv == 0) return 0; // защита от вырожденной калибровки

		uint16_t value_mv = Analog::GetMuxMv(Analog::PORT_IN4);

		const uint32_t value = (value_mv > zero_mv) ? (value_mv - zero_mv) : 0;
		if(value >= span_mv) return span_kpa;

		return (uint16_t)((value * span_kpa + span_mv / 2) / span_mv);
	}

	// Текущее давление с датчика, кПа (с усреднением)
	uint16_t GetPressure()
	{
		return pressure_average.Get();
	}

	// Управление компрессором
	void CompressorCtrl(bool on)
	{
		PowerOutBase::state_t ns = (on) ? PowerOutBase::STATE_ON : PowerOutBase::STATE_OFF;
		Outputs::ports.CtrlWrite(Outputs::PORT_Hi, ns);

		return;
	}

	// Управление спускным клапаном
	void DrainValveCtrl(bool on)
	{
		PowerOutBase::state_t ns = (on) ? PowerOutBase::STATE_ON : PowerOutBase::STATE_OFF;
		Outputs::ports.CtrlWrite(Outputs::PORT_1, ns);

		return;
	}

	// Корректное значение режима: 0, 1..3 (пресеты), 255 (ручной)
	bool IsValidMode(uint8_t mode)
	{
		return (mode == MODE_OFF) || (mode == MODE_MANUAL) ||
		       (mode >= MODE_PRESET_1 && mode <= sizeofarray(CFG.presets));
	}

	// Смена режима работы.
	// Пресет обновляет целевое давление, выкл/ручной - не меняют.
	// Недопустимые значения игнорируются.
	void OnChangeMode(mode_t new_mode)
	{
		if(!IsValidMode((uint8_t)new_mode)) return;

		if(new_mode >= MODE_PRESET_1 && new_mode <= sizeofarray(CFG.presets))
		{
			CFG.pressure_target = CFG.presets[new_mode - MODE_PRESET_1];
		}

		CFG.mode = new_mode;

		return;
	}

	// Установка целевого давления, кПа
	void OnChangeValue(uint16_t value_kpa)
	{
		CFG.pressure_target = value_kpa;

		return;
	}


	// Команды управления через CAN //

	void SetMode(uint8_t fId, uint8_t value)
	{
		if(fId != 1) return; // только CAN_FUNC_SET_IN
		return OnChangeMode((mode_t)value);
	}

	uint8_t GetMode()
	{
		return CFG.mode;
	}

	// Ручное изменение давления разрешено только в ручном режиме (MODE_MANUAL).
	// В режимах пресета значение игнорируется - сначала нужно вручную
	// перейти в MODE_MANUAL.
	void SetValue(uint8_t fId, uint16_t value_kpa)
	{
		if(fId != 1) return; // только CAN_FUNC_SET_IN
		if(CFG.mode != MODE_MANUAL) return;

		OnChangeValue(value_kpa);
	}

	uint16_t GetValue()
	{
		return CFG.pressure_target;
	}

	//  //


	inline void Setup()
	{
		// Восстановление режима из конфигурации (мусор -> безопасный выкл)
		uint8_t mode = CFG.mode;
		if(!IsValidMode(mode)) mode = MODE_OFF;

		OnChangeMode((mode_t)mode);

		// Стартовое значение фильтра - текущее давление с датчика
		pressure_average.Set(ReadPressure());

		return;
	}

	inline void Loop(uint32_t &current_time)
	{
		static uint32_t last_tick_logic = 0;
		if(current_time - last_tick_logic > TICK_TIME)
		{
			// Реальное время с прошлого цикла логики, мс
			const uint32_t elapsed_ms = current_time - last_tick_logic;
			last_tick_logic = current_time;

			pressure_average.Push(ReadPressure());

			if(CFG.mode != MODE_OFF)
			{
				const uint16_t pressure = GetPressure();
				const uint16_t target = CFG.pressure_target;

				// Аварийное отключение, если компрессор работает слишком долго.
				// Время считается непрерывно, пока компрессор включён.
				bool emergency = false;
				if(state == STATE_COMPRESSOR_ON)
				{
					compressor_run_ms += elapsed_ms;

					if(compressor_run_ms >= CFG.compressor_max_run_ms)
						emergency = true;
				}

				if(emergency)
				{
					CompressorCtrl(false);
					DrainValveCtrl(false);

					compressor_run_ms = 0;
					state = STATE_NONE;
					CFG.mode = MODE_OFF;

					// TODO: CANEvent - компрессор работал слишком долго и был отключён
				}
				else if(pressure > target + HYST_PRESSURE)
				{
					// Давление выше цели - стравливаем через спускной клапан
					if(state != STATE_DRAINVALVE_ON)
					{
						CompressorCtrl(false);
						DrainValveCtrl(true);

						state = STATE_DRAINVALVE_ON;
					}
				}
				else if(pressure + HYST_PRESSURE < target)
				{
					// Давление ниже цели - накачиваем компрессором
					if(state != STATE_COMPRESSOR_ON)
					{
						CompressorCtrl(true);
						DrainValveCtrl(false);

						compressor_run_ms = 0;
						state = STATE_COMPRESSOR_ON;
					}
				}
				else
				{
					// Зона гистерезиса - доводим давление до цели и выключаем выходы
					if(state == STATE_COMPRESSOR_ON && pressure >= target)
					{
						CompressorCtrl(false);

						state = STATE_NONE;
					}

					if(state == STATE_DRAINVALVE_ON && pressure <= target)
					{
						DrainValveCtrl(false);

						state = STATE_NONE;
					}
				}
			}
			else
			{
				if(state == STATE_COMPRESSOR_ON)
					CompressorCtrl(false);

				if(state == STATE_DRAINVALVE_ON)
					DrainValveCtrl(false);

				state = STATE_NONE;
			}
		}

		current_time = HAL_GetTick();

		return;
	}
};

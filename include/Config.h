#pragma once
#include <inttypes.h>
#include <CUtils.h>

namespace Config
{
	// Версия структуры конфигурации
	static constexpr uint8_t CFG_VERSION = 4;

	// Смещение начала блока с конфигом, в страницах
	static constexpr uint16_t NOR_PAGE_OFFSET = 0;

	// Кол-во страниц, выделенных под настройки для поочередной записи
	static constexpr uint16_t NOR_PAGE_COUNT = 16;

	structpack config_body_t
	{
		structpack
		{
			bool maintenance = true;	// Режим настройки
			uint16_t base_id = 0x01A0;	// Базовый CAN ID
			uint16_t vref = 3300;		// Опорное напряжение ADC, мВ
			int16_t correction = 0;		// Коррекция ADC измерений, 0.01%

			uint8_t _fill[32 - 7] = {};
		} system;
		
		structpack
		{
			// Режим работы (Suspension::mode_t):
			// 0 - выкл, 1..3 - выбор пресета, 255 - ручное управление
			uint8_t mode = 0;

			// Целевое давление, кПа
			uint16_t pressure_target = 0;

			// Пресеты давления, кПа.
			// Пересчитаны из прежних значений АЦП {500, 1000, 1500}:
			// АЦП -> мВ (делитель 10400/10000, Vref 3.3 В) -> кПа
			// (датчик 0.5-4.5 В / 1.6 МПа)
			uint16_t presets[3] = {129, 458, 786};

			// Максимальное время непрерывной работы компрессора, мс
			uint32_t compressor_max_run_ms = 120000;

			// Калибровка датчика давления (линейная двухточечная):
			// sensor_zero_mv - сигнал датчика (мВ) при нулевом давлении,
			// sensor_span_mv - ширина диапазона сигнала (мВ) от нуля до
			// полной шкалы, sensor_span_kpa - давление полной шкалы, кПа.
			// Дефолт под датчик 0.5-4.5 В / 1.6 МПа.
			uint16_t sensor_zero_mv = 500;
			uint16_t sensor_span_mv = 4000;
			uint16_t sensor_span_kpa = 1600;
		} suspension;
	};
};

#include "ConfigCore.h"

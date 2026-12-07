/* Copyright 2023 Dual Tachyon
 * https://github.com/DualTachyon
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 *     Unless required by applicable law or agreed to in writing, software
 *     distributed under the License is distributed on an "AS IS" BASIS,
 *     WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 *     See the License for the specific language governing permissions and
 *     limitations under the License.
 */

#include <stdint.h>
#include <string.h>
#include <stdio.h>     // NULL

#ifdef ENABLE_AM_FIX
	#include "am_fix.h"
#endif

#include "audio.h"
#include "board.h"
#include "misc.h"
#include "radio.h"
#include "settings.h"
#include "version.h"

#include "app/app.h"
#include "app/dtmf.h"
#include "bsp/dp32g030/gpio.h"
#include "bsp/dp32g030/syscon.h"

#include "driver/backlight.h"
#include "driver/bk4819.h"
#include "driver/gpio.h"
#include "driver/system.h"
#include "driver/systick.h"
#ifdef ENABLE_UART
	#include "driver/uart.h"
#endif

#include "helper/battery.h"
#include "helper/boot.h"

#include "ui/lock.h"
#include "ui/welcome.h"
#include "ui/menu.h"
#include "ceccommon.h"

#ifdef CEC_BRINGUP_DIAG
	#include "driver/py25q16.h"
	#include "driver/st7565.h"
	#include "driver/keyboard.h"
	#include "ui/helper.h"
	#include "external/printf/printf.h"
#endif

void _putchar(__attribute__((unused)) char c)
{

#ifdef ENABLE_UART
	UART_Send((uint8_t *)&c, 1);
#endif

}

#ifdef CEC_BRINGUP_DIAG
/* Audible progress marker: screen N beeps N times, so the boot stage can be
 * identified by ear as well as by the display. */
static void BRINGUP_Beeps(unsigned int count)
{
	while (count--)
	{
		AUDIO_PlayBeep(BEEP_880HZ_60MS_TRIPLE_BEEP);
		SYSTEM_DelayMs(350);
	}
}

/* Bring-up diagnostics: two screens, big font, then the normal boot continues.
 * Screen 1 = battery measurement chain, screen 2 = RF front end + keypad. */
static void BRINGUP_DiagScreen(void)
{
	char line[32];
	uint16_t adc = 0;
	uint16_t cur = 0;
	uint16_t r3b;
	uint16_t r00;
	uint16_t rssi;
	uint32_t freq;
	uint8_t  key;

	BOARD_ADC_GetBatteryInfo(&adc, &cur);

	/* ---- screen 1: battery ---- */
	UI_DisplayClear();

	sprintf(line, "ADC %u", adc);
	UI_PrintString(line, 0, 127, 0, 10);

	sprintf(line, "V%u L%u", gBatteryVoltageAverage, gBatteryDisplayLevel);
	UI_PrintString(line, 0, 127, 2, 10);

	sprintf(line, "C3 %u M%u", gBatteryCalibration[3], gEeprom.POWER_ON_DISPLAY_MODE);
	UI_PrintString(line, 0, 127, 4, 10);

	sprintf(line, "PWR %u", gBatteryCurrentVoltage);
	UI_PrintString(line, 0, 127, 6, 10);

	ST7565_BlitFullScreen();
	BRINGUP_Beeps(1);
	BACKLIGHT_TurnOn();
	SYSTEM_DelayMs(12000);

	/* ---- screen 3: storage / first-boot initialisation ---- */
	{
		uint8_t  ee[8];
		uint32_t f1, f2, f3;

		f1 = SETTINGS_FetchChannelFrequency(MR_CHANNEL_FIRST + 0);
		f2 = SETTINGS_FetchChannelFrequency(MR_CHANNEL_FIRST + 1);
		f3 = SETTINGS_FetchChannelFrequency(MR_CHANNEL_FIRST + 2);

		UI_DisplayClear();

		EEPROM_ReadBuffer(0x0E70, ee, 8);
		sprintf(line, "E70 %02X%02X%02X%02X%02X%02X%02X%02X",
			ee[0], ee[1], ee[2], ee[3], ee[4], ee[5], ee[6], ee[7]);
		UI_PrintStringSmallNormal(line, 0, 127, 0);

		EEPROM_ReadBuffer(0x0E78, ee, 8);
		sprintf(line, "E78 %02X%02X%02X%02X%02X%02X%02X%02X",
			ee[0], ee[1], ee[2], ee[3], ee[4], ee[5], ee[6], ee[7]);
		UI_PrintStringSmallNormal(line, 0, 127, 1);

		sprintf(line, "CH1 %u.%03u", f1 / 100000u, (f1 / 100u) % 1000u);
		UI_PrintStringSmallNormal(line, 0, 127, 2);
		sprintf(line, "CH2 %u.%03u", f2 / 100000u, (f2 / 100u) % 1000u);
		UI_PrintStringSmallNormal(line, 0, 127, 3);
		sprintf(line, "CH3 %u.%03u", f3 / 100000u, (f3 / 100u) % 1000u);
		UI_PrintStringSmallNormal(line, 0, 127, 4);

		EEPROM_ReadBuffer(0x1F40, ee, 8);
		sprintf(line, "CAL %02X%02X %02X%02X C3=%u",
			ee[0], ee[1], ee[2], ee[3], gBatteryCalibration[3]);
		UI_PrintStringSmallNormal(line, 0, 127, 5);

		sprintf(line, "BL %u %u V%u", gEeprom.BACKLIGHT_MAX, gEeprom.BACKLIGHT_TIME, gEeprom.VOX_LEVEL);
		UI_PrintStringSmallNormal(line, 0, 127, 6);

		sprintf(line, "ID %06X", (unsigned int)PY25Q16_ReadID());
		UI_PrintStringSmallNormal(line, 0, 127, 7);

		ST7565_BlitFullScreen();
	BRINGUP_Beeps(2);
		SYSTEM_DelayMs(15000);
	}

	/* ---- screen 2: BK4819 + keypad ---- */
	r3b = BK4819_ReadRegister(BK4819_REG_3B);
	r00 = BK4819_ReadRegister(BK4819_REG_00);
	key = (uint8_t)KEYBOARD_Poll();
	rssi = BK4819_GetRSSI();
	freq = (uint32_t)(gRxVfo->freq_config_RX.Frequency / 1000u);

	UI_DisplayClear();

	sprintf(line, "R3B %04X", r3b);
	UI_PrintString(line, 0, 127, 0, 10);

	sprintf(line, "R00 %04X", r00);
	UI_PrintString(line, 0, 127, 2, 10);

	sprintf(line, "RSSI %u", rssi);
	UI_PrintString(line, 0, 127, 4, 10);

	sprintf(line, "F%u K%u P%u", freq, key, GPIO_IsInputPinSet(GPIO_PIN_PTT) ? 0u : 1u);
	UI_PrintString(line, 0, 127, 6, 10);

	ST7565_BlitFullScreen();
	BRINGUP_Beeps(3);
	SYSTEM_DelayMs(15000);

	/* ---- screen 3: live monitor ----
	 * RSSI should react when a signal (or the antenna noise) is present and
	 * the key code must follow the keypad, which proves RX and keys work. */
	for (unsigned int frame = 0; frame < 100; frame++)
	{
		rssi = BK4819_GetRSSI();
		key = (uint8_t)KEYBOARD_Poll();

		UI_DisplayClear();

		UI_PrintString("LIVE", 0, 127, 0, 10);

		sprintf(line, "RSSI %u", rssi);
		UI_PrintString(line, 0, 127, 2, 10);

		sprintf(line, "K%u P%u", key, GPIO_IsInputPinSet(GPIO_PIN_PTT) ? 0u : 1u);
		UI_PrintString(line, 0, 127, 4, 10);

		sprintf(line, "F%u", freq);
		UI_PrintString(line, 0, 127, 6, 10);

		ST7565_BlitFullScreen();
		SYSTEM_DelayMs(200);
	}
}
#endif

void Main(void)
{
	/* Peripheral clocks are enabled by the individual PY32 drivers
	 * (BOARD_GPIO_Init, SYSTICK_Init, ST7565_Init, ...).  The DP32G030
	 * SYSCON clock-gate register does not exist on the PY32. */

	SYSTICK_Init();
	BOARD_Init();

	boot_counter_10ms = 250;   // 2.5 sec

#ifdef ENABLE_UART
	/* 38400 Bd is the CEC/programming-cable default on this driver. */
	UART_InitBaud(38400);
	UART_Send(Version, strlen(Version));
#endif

	// Not implementing authentic device checks

	memset(gDTMF_String, '-', sizeof(gDTMF_String));
	gDTMF_String[sizeof(gDTMF_String) - 1] = 0;

	BK4819_Init();

	BOARD_ADC_GetBatteryInfo(&gBatteryCurrentVoltage, &gBatteryCurrent);

	SETTINGS_InitEEPROM();
	SETTINGS_WriteBuildOptions();
	SETTINGS_LoadCalibration();

	RADIO_ConfigureChannel(0, VFO_CONFIGURE_RELOAD);
	RADIO_ConfigureChannel(1, VFO_CONFIGURE_RELOAD);

	RADIO_SelectVfos();

	/* First boot on this radio: the flash still carries another firmware's
	 * layout, so lay down the CEC defaults (this needs gRxVfo, hence the
	 * position after RADIO_SelectVfos). */
	if (SETTINGS_EnsureInitialized())
	{
		RADIO_ConfigureChannel(0, VFO_CONFIGURE_RELOAD);
		RADIO_ConfigureChannel(1, VFO_CONFIGURE_RELOAD);
		RADIO_SelectVfos();
	}

	RADIO_SetupRegisters(true);

	for (unsigned int i = 0; i < ARRAY_SIZE(gBatteryVoltages); i++)
		BOARD_ADC_GetBatteryInfo(&gBatteryVoltages[i], &gBatteryCurrent);

	BATTERY_GetReadings(false);

#ifdef ENABLE_AM_FIX
	AM_fix_init();
#endif

const BOOT_Mode_t  BootMode = BOOT_GetMode();

#ifdef CEC_BRINGUP_DIAG
	BRINGUP_DiagScreen();
#endif

	if (BootMode == BOOT_MODE_F_LOCK)
	{
		gF_LOCK = true;            // flag to say include the hidden menu items
	}

	// count the number of menu items
	gMenuListCount = 0;
	while (MenuList[gMenuListCount].name[0] != '\0') {
		if(!gF_LOCK && MenuList[gMenuListCount].menu_id == FIRST_HIDDEN_MENU_ITEM)
			break;

		gMenuListCount++;
	}

	// wait for user to release all butts before moving on
	if (!GPIO_IsInputPinSet(GPIO_PIN_PTT) ||
	     KEYBOARD_Poll() != KEY_INVALID ||
		 BootMode != BOOT_MODE_NORMAL)
	{	// keys are pressed
		UI_DisplayReleaseKeys();
		BACKLIGHT_TurnOn();

		// 500ms
		for (int i = 0; i < 50;)
		{
			i = (GPIO_IsInputPinSet(GPIO_PIN_PTT) && KEYBOARD_Poll() == KEY_INVALID) ? i + 1 : 0;
			SYSTEM_DelayMs(10);
		}
		gKeyReading0 = KEY_INVALID;
		gKeyReading1 = KEY_INVALID;
		gDebounceCounter = 0;
	}

	/* A reading below ~5.0 V cannot come from a powered radio: it means the
	 * battery monitor is not usable yet (wrong divider/calibration), not that
	 * the pack is empty.  Only a plausible-but-low voltage is allowed to take
	 * the reduced-service path that switches the display off. */
	if (!gChargingWithTypeC && gBatteryDisplayLevel == 0 && gBatteryVoltageAverage >= 500)
	{
		FUNCTION_Select(FUNCTION_POWER_SAVE);

		if (gEeprom.BACKLIGHT_TIME < (ARRAY_SIZE(gSubMenu_BACKLIGHT) - 1)) // backlight is not set to be always on
			BACKLIGHT_TurnOff();	// turn the backlight OFF
		else
			BACKLIGHT_TurnOn();  	// turn the backlight ON

		gReducedService = true;
	}
	else
	{
		UI_DisplayWelcome();

		BACKLIGHT_TurnOn();

		if (gEeprom.POWER_ON_DISPLAY_MODE != POWER_ON_DISPLAY_MODE_NONE)
		{	// 2.55 second boot-up screen
			while (boot_counter_10ms > 0)
			{
				if (KEYBOARD_Poll() != KEY_INVALID)
				{	// halt boot beeps
					boot_counter_10ms = 0;
					break;
				}
#ifdef ENABLE_BOOT_BEEPS
				if ((boot_counter_10ms % 25) == 0)
					AUDIO_PlayBeep(BEEP_880HZ_40MS_OPTIONAL);
#endif
			}
		}

#ifdef ENABLE_PWRON_PASSWORD
		if (gEeprom.POWER_ON_PASSWORD < 1000000)
		{
			bIsInLockScreen = true;
			UI_DisplayLock();
			bIsInLockScreen = false;
		}
#endif

		BOOT_ProcessMode(BootMode);

		((void)0);

		gUpdateStatus = true;

#ifdef ENABLE_VOICE
		{
			uint8_t Channel;

			AUDIO_SetVoiceID(0, VOICE_ID_WELCOME);

			Channel = gEeprom.ScreenChannel[gEeprom.TX_VFO];
			if (IS_MR_CHANNEL(Channel))
			{
				AUDIO_SetVoiceID(1, VOICE_ID_CHANNEL_MODE);
				AUDIO_SetDigitVoice(2, Channel + 1);
			}
			else if (IS_FREQ_CHANNEL(Channel))
				AUDIO_SetVoiceID(1, VOICE_ID_FREQUENCY_MODE);

			AUDIO_PlaySingleVoice(0);
		}
#endif


#ifdef ENABLE_NOAA    
		RADIO_ConfigureNOAA();
#endif
	}
	//CEC_Spectrum_WithWaterFall();
	//DigitalModeStart(99);	//WSPR MODE (Stand alone) 0:FT8, 1 : FT4, 2: WSPR
	//CEC_FMRadio();

if (DigitalMode)
{
  CEC_SendRemoteData(0x21, 0xB1 /* CEC_CMD_REBOOT */, 0, 0, 0);

#ifdef ENABLE_CEC_INTERFACE_CABLE
    CECSWUartInit();
#else    
    UART_InitBaud(57600);
#endif    
}

	while (true) {
		APP_Update();

		if (DigitalMode)
			ProcessRemoteControl(0);

		if (gNextTimeslice) {

			APP_TimeSlice10ms();

			if (gNextTimeslice_500ms) 
			{
				if (ScreenDelayTime > 0)
				{
					ScreenDelayTime--;
					gUpdateDisplay = true;
				}

				APP_TimeSlice500ms();
				CEC_TimeSlice500ms();
			}
		}
	}
}

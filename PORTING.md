# CEC → Quansheng UV-K1 / UV-K5 V3 (PY32F071) port

State after the 2026-11-17 evening session.

## Build

```bash
# on mint@192.168.50.37
cd /home/mint/uvk1/CEC-V3
docker run --rm -v "$PWD":/src -w /src uvk1-uvk5v3 cmake --preset CEC
docker run --rm -v "$PWD":/src -w /src uvk1-uvk5v3 cmake --build build/CEC -j4
```

Artifacts: `build/CEC/cec.k1.bin`, `.elf`, `.map`.

* FLASH 62.9 KB / 118 KB (53 %)
* RAM 7.6 KB / 16 KB (47 %)

The new `CEC` CMake preset is a plain (non-multiboot) build of target `cec.k1`,
so the `check_mb_ramfunc` gate does not apply.

## What was fixed in this session

* `App/CMakeLists.txt` (source list generated from the CEC Makefile) now also
  compiles `driver/uart.c`, `driver/eeprom_compat.c` (SPI-flash EEPROM layer
  used by the PY32 boards), `driver/adc.c`, `driver/aes.c`, `driver/bk4819.c`,
  `driver/crc.c`, `driver/flash.c`. `driver/bk4829.c` and `driver/spi.c` were
  dropped (duplicate `BK4819_PlayDTMFEx` / unused DP32 SPI).
* API adaptation of the CEC code to the X4N4X PY32 drivers:
  `EEPROM_ReadBuffer`/`EEPROM_WriteBuffer` 2-arg calls now pass a size of 8,
  `BK4819_SetFilterBandwidth()` lost its `Modulation` argument,
  `BK4819_PlayRoger()` gets a bandwidth argument,
  `BK4819_ENABLE_CxCSS/CDCSS` added, `BK4819_FILTER_BW_CW` added to the enum.
* `driver/uart.c`: `UART_InitBaud(baud)` added (`UART_Init()` = 38400);
  CEC main uses 57600 for the digital-mode cable.
* **`board.c` rewritten for the PY32**: the DP32G030 PORTCON/GPIO register
  block does not exist on the PY32, so the board init is now the X4N4X
  LL-based implementation (keypad, LCD, BK4819, SPI flash, backlight, ADC).
* **`driver/adc.c` rewritten for the PY32**: the CEC ADC API
  (`ADC_Configure/Start/GetValue/...`) is mapped onto ADC1 through the LL
  driver. The DP32 SARADC register block is gone.
* `driver/systick.c`: `SysTick_Handler()` now calls `SystickHandler()`, which
  drives `gNextTimeslice` / `gNextTimeslice_500ms` / `gNextTimeslice40ms`
  (nothing was generating the 10 ms tick before).
* `driver/backlight.c`: `value[]` brightness table made unconditional,
  `BACKLIGHT_Sound()` compiled only for `ENABLE_FEAT_X4N4X`.
* `driver/st7565.c`: `k5viewer.h` include guarded by
  `ENABLE_FEAT_X4N4X_K5VIEWER` (file is not part of the CEC build).
* `main.c`: DP32G030 `SYSCON_DEV_CLK_GATE` write removed (each PY32 driver
  enables its own clock).
* **`cectimer.c` rewritten for the PY32**: TIM1 (1 MHz, 48 MHz / 48) replaces
  the DP32G030 TIMER_BASE0 high-count channel; reload 1000 us = 1 ms,
  820 us = one 1200 Bd APRS bit, 4 us for FT8.  `TIM1_BRK_UP_TRG_COM_IRQHandler`
  increments `timeIncVal`, so `millis()` / the APRS, morse and digital-mode
  pacing work again.

## Verification

* Clean from-scratch build (`rm -rf build/CEC`, `cmake --preset CEC`,
  `cmake --build build/CEC`): 94/94 objects, exit code 0, no errors or
  undefined symbols.
* Vector table checked: initial SP 0x20004000, reset 0x08002d21,
  SysTick 0x0800edd7.
* Binary scanned for absolute DP32G030 peripheral addresses
  (0x40060000-0x40070000): none left.

## First hardware test (2026-11-17)

Flashing the first build produced a dark screen on power-on, but holding MENU
at boot displayed "RELEASE / ALL KEYS".  That proves ST7565, the keypad and the
10 ms tick work; the boot then took the reduced-service branch of `Main()`:

* `SETTINGS_LoadCalibration()` read the battery calibration from EEPROM 0x1F40,
  which `eeprom_compat` translates into the memory-channel area (physical
  0x001F40) rather than the calibration sector.  `gBatteryCalibration[3]` is the
  divisor of `gBatteryVoltageAverage = Voltage * 760 / cal[3]`, so a junk divisor
  made the reading look "critical" (level 0) and `Main()` switched the backlight
  off and entered `FUNCTION_POWER_SAVE` — a black screen with nothing drawn.

Fixes:

* `eeprom_compat.c`: the CEC calibration window 0x1E00..0x1FFF now translates to
  physical 0x010000 (the sector the UV-K1 keeps its factory calibration in),
  which covers battery/RSSI calibration, the TX power table and the BK4819 xtal
  trim.
* `settings.c`: `gBatteryCalibration[3]` falls back to 2000 when it is outside
  the MENU_BATCAL range 1500..3500, so a wiped or misplaced calibration sector
  cannot trap the radio in reduced service.
* `main.c`: the reduced-service branch is skipped when
  `gBatteryVoltageAverage == 0` (monitor not delivering data is not the same as
  an empty pack).  Later relaxed to "only below 5.0 V counts as critical", so a
  miscalibrated ADC cannot switch the display off.

## Second session (2026-12-07, host 192.168.50.29)

* The tree was moved to a new build host; `build_cec.py` in the workspace root
  now does pack → scp → configure/build → fetch in one command.
* First-boot initialisation (`SETTINGS_EnsureInitialized()` in `settings.c`,
  called from `Main()` right after `RADIO_SelectVfos()`): if the settings block
  at 0x0E70..0x0EA7 reads back as 0xFF, the firmware wipes the 200 MR channel
  records, runs `SETTINGS_FactoryReset(true)`, then persists the sanitised
  defaults.  Without this the radio inherits another firmware's EEPROM layout
  and every channel decodes to nonsense.  It shows "CEC INIT / PLEASE WAIT"
  while the flash is being rewritten.
* `CEC_BRINGUP_DIAG` build (preset `CECDiag`) shows two 15-second screens:
  ADC raw / voltage / level / calibration, then BK4819 REG_3B + REG_00 read
  back, RSSI, chosen RX frequency in kHz, live key code and PTT state, and a
  20-second live monitor where RSSI/key/PTT update in real time.
* **The build now enables the feature set of the original CEC Makefile**
  (`ENABLE_UART`, `ENABLE_VOX`, `ENABLE_FLASHLIGHT`, `ENABLE_AM_FIX`,
  `ENABLE_AUDIO_BAR`, `ENABLE_RSSI_BAR`, `ENABLE_WIDE_RX`, `ENABLE_BIG_FREQ`,
  `ENABLE_F1...`, the digital modes `ENABLE_CEC_APRS/CAT/CWTX/CW_DECODE/
  RTTY/SSTV/FT4_FT8`, `ENABLE_SSTV_APRS_SIDETOME` and the menu/scan options).
  Before this the CMake port defined none of them, so the firmware was a
  stripped build: no UART, no VOX, no flashlight, no digital modes.
  FLASH 68 964 B (57 %), RAM 8 000 B (49 %).
* `driver/aes.c` replaced with a portable AES-128-CBC implementation (the
  DP32G030 AES peripheral does not exist on the PY32). Verified on the build
  host against the NIST SP 800-38A AES-128-CBC vector, including the
  `pOut == pIv` aliasing the caller uses (`test_aes.c` in the workspace).
* `app/uart.c` used to read the DP32G030 DMA status register
  (`DMA_CH0->ST & 0xFFF`) for the circular write position. It now calls
  `UART_GetWriteIndex()` (new in `driver/uart.c`), implemented as
  `sizeof(UART_DMA_Buffer) - LL_DMA_GetDataLength(DMA1, DMA_CHANNEL)`.
* `ENABLE_VOLT_HIGH_CHECK` is deliberately *not* enabled: it blocks TX when
  `gBatteryDisplayLevel > 6`, and until the battery calibration is confirmed on
  hardware a wrong reading would look like a dead transmitter.
* `CECDiag` gained a third (small-font) screen with the raw 0x0E70/0x0E78
  settings bytes, the first three memory-channel frequencies, the calibration
  bytes and `C3`, which shows whether the first-boot initialisation persisted.

## Third session (still 2026-12-07)

* **Audio ADC channel**: `cecmorse.c` and `cecswuart.c` sampled `ADC_CH3` for
  the demodulated RX audio.  On this board channel 3 is PA3 -- the SPI flash
  chip select -- while the audio capture input is PA4 (ADC channel 4).  Both
  call sites now use `ADC_CH_AUDIO` (`adc.h`), and `BOARD_ADC_Init()` switches
  PA4 to analog mode.
* **EEPROM mapping verified on the host**: `test_eeprom_map.c` compiles
  `driver/eeprom_compat.c` unchanged with stubbed flash functions and checks
  ten logical addresses (settings, MR channels, DTMF, RSSI/battery/BK4819
  calibration, build options).  All ten land where expected, including
  0x1F40 -> physical 0x010140.
* `build_cec.py` takes `--host` now, so a different build machine is one flag
  away.  It also runs image checks on every fetched `.bin` and fails the run if
  any of them breaks: image fits the 118 KB flash region, initial SP in RAM,
  reset vector in flash, SysTick and TIM1 vectors point at real handlers (not
  `Default_Handler`), and no 32-bit constant lands in the DP32G030 peripheral
  window 0x40060000..0x4006FFFF.
* **Dead-flash protection**: `PY25Q16_ReadID()` (JEDEC 0x9F) was added, and the
  first-boot initialisation is skipped when the chip reads back as 0x000000 /
  0x00FFFFFF.  Before this a missing flash would leave `WaitWIP()` spinning on
  every one of the thousand-odd writes (10 s each).
* **First-boot marker fixed**: the old test ("settings block still reads 0xFF")
  never fires on a radio that already ran another PY32 firmware, because that
  region then holds foreign, non-0xFF data.  Initialisation is now keyed on an
  8-byte magic (`CECK1-P0`) at physical 0x012000 (the free sector right after
  the logo), which only this port writes.  It is read on boot, written at the
  end of the initialisation; a missing flash (bad JEDEC ID) skips the whole
  procedure.
* **Verification sweep**: every `*_Init` declared in `driver/*.h` is reachable
  from `BOARD_Init()`/`Main()` (BACKLIGHT, BK4819, CRC, PY25Q16, ST7565,
  SYSTICK, UART); `FLASH_Init`/`SPI0_Init`/`VCP_Init`/`VOICE_Init` are unused.
  Vector table of the built image checked: SysTick = 0x0801007F,
  TIM1_BRK_UP_TRG_COM = 0x08004D31, DMA1_Channel4_5_6_7 = 0x0800F931 -- real
  handlers, not `Default_Handler`.  A clean rebuild reproduces the binary
  byte-for-byte (sha256 `a02093a976b03209...`).

* **Warning cleanup** (round 9): `CEC_SendRemoteData()` and `GetLastPosition()`
  were declared non-void but never returned a value (undefined behaviour when
  the caller uses the result) -- both now return.  `BK4819_EnableFrequencyScan`
  / `BK4819_DisableFrequencyScan` existed in `bk4819.c` but were missing from
  `bk4819.h`, so `app/scanner.c` called them through an implicit `int`
  declaration; the prototypes are now in the header.  `symbol_count` and
  `tone_delay` in the digital-mode TX path are initialised.

## Still open (runtime)

* Digital modes (FT8/FT4/WSPR/RTTY/APRS/SSTV): `cectimer.c` is ported to TIM1
  and the feature set is compiled in, but the audio sampling path has not been
  verified on hardware.
* Bench verification pending: battery/ADC numbers, BK4819 SPI read-back, RSSI,
  keypad codes and the audio path are all exposed by the `CECDiag` build.

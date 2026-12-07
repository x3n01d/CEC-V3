# CEC firmware for Quansheng UV-K1 / UV-K5 V3 (PY32F071)

[English](#english) · [Русский](#русский) · [Українська](#українська)

---

## English

**Status: work in progress.** The firmware builds and produces a flashable
image; one early build was confirmed to boot on real hardware and draw the
main screen. The current builds have not been re-tested on a radio yet, so
treat them as experimental.

This repository is a community port of the **CEC** firmware
([phdlee/uvk5cec](https://github.com/phdlee/uvk5cec), written by KD8CEC for
the UV-K5 V1) to the **Quansheng UV-K1 / UV-K5 V3**, which uses a Puya
PY32F071 instead of the DP32G030.

The PY32F071 hardware layer, build system and PY32 drivers come from the
**X4N4X** firmware
([uv-k1-k5v3-firmware-custom](https://github.com/armel/uv-k1-k5v3-firmware-custom)).

## Current state

Works (verified):

- clean build for the PY32F071, 69 008 bytes, 57 % of the 118 KB flash,
  8 000 bytes of RAM (49 %);
- deterministic build (a clean rebuild reproduces the binary byte for byte);
- one early build booted on hardware, initialised the ST7565 display and
  showed the main screen (two VFO lines).

Implemented but **not yet verified on hardware**:

- battery voltage measurement and calibration;
- BK4819 receive/transmit and the audio path;
- settings persistence in the SPI flash;
- the digital modes (APRS / CW / RTTY / SSTV / FT8) and their timer.

## What the port changes

The CEC application code is kept; everything that touched DP32G030 registers
was rewritten for the PY32:

- `board.c` — pin map, keypad, LCD, BK4819, SPI flash, backlight, ADC;
- `driver/adc.c` — the CEC ADC API on top of the PY32 ADC1;
- `driver/systick.c` — SysTick now drives the CEC 10 ms scheduler tick;
- `driver/uart.c` / `app/uart.c` — the DMA write index is read from the PY32
  DMA channel instead of `DMA_CH0->ST`;
- `cectimer.c` — the CEC digital-mode timer runs on TIM1 (1 MHz time base);
- `driver/aes.c` — portable software AES-128-CBC (the DP32 AES peripheral does
  not exist on the PY32); verified against the NIST SP 800-38A vector;
- `driver/eeprom_compat.c` — CEC EEPROM addresses are translated into the
  PY25Q16 flash; the factory calibration window (0x1E00..0x1FFF) is redirected
  to the calibration sector at physical 0x010000;
- `settings.c` — first-boot initialisation keyed on an 8-byte marker in a free
  sector; it wipes the foreign memory channels and writes CEC defaults
  (145.000 / 145.500 / 433.000 / 433.200 / 433.500 MHz);
- the full feature set of the original CEC Makefile is enabled
  (`ENABLE_UART`, `ENABLE_VOX`, `ENABLE_FLASHLIGHT`, `ENABLE_AM_FIX`,
  `ENABLE_RSSI_BAR`, `ENABLE_AUDIO_BAR`, `ENABLE_WIDE_RX`,
  `ENABLE_CEC_APRS/CAT/CWTX/CW_DECODE/RTTY/SSTV/FT4_FT8`, ...).

See `PORTING.md` for the complete change list.

## Build

Requires Docker (the image bundles the `arm-none-eabi` toolchain).

```bash
docker run --rm -v "$PWD":/src -w /src uvk1-uvk5v3 cmake --preset CEC
docker run --rm -v "$PWD":/src -w /src uvk1-uvk5v3 cmake --build build/CEC -j4
```

Output: `build/CEC/cec.k1.bin` (raw image for 0x08000000).

A diagnostics build with boot screens is available as the `CECDiag` preset:

```bash
docker run --rm -v "$PWD":/src -w /src uvk1-uvk5v3 cmake --preset CECDiag
docker run --rm -v "$PWD":/src -w /src uvk1-uvk5v3 cmake --build build/CECDiag -j4
```

## Flashing

Flash `cec.k1.bin` the same way you flash other custom UV-K1/UV-K5 V3
firmware. On the first boot the radio shows `CEC INIT / PLEASE WAIT` for a
few seconds while it rewrites the settings and channel area.

> **Warning.** The first-boot initialisation overwrites the first ~8 KB of the
> SPI flash, where other firmwares (X4N4X, Delta, ...) keep their memory
> channels and settings. The calibration sector (0x010000) and the boot logo
> are not touched.

## Diagnostics build

`CECDiag` shows four screens and beeps the screen number (1, 2, 3), so the
boot stage can be identified without a working display:

1. battery: `ADC` raw, `V` voltage in 10 mV, `L` level, `C3` calibration divisor;
2. memory/EEPROM: settings bytes, first three channel frequencies, flash JEDEC ID;
3. RF: BK4819 registers 0x3B/0x00, RSSI, RX frequency, live key/PTT;
4. a 20-second live monitor.

## How you can help

The most useful contribution right now is a hardware report:

- flash `CECDiag` and note the numbers on screens 1–3;
- does the radio receive, transmit, produce audio, keep settings after power
  cycle;
- open the menu: do the digital-mode entries work.

Bug reports with the exact screen content are worth more than patches right
now, because most of the remaining work is hardware verification.

## Credits and license

This is a derivative of several open-source projects:

- **CEC firmware** — KD8CEC, https://github.com/phdlee/uvk5cec
- **UV-K5 firmware** — Dual Tachyon,
  https://github.com/DualTachyon/uv-k5-firmware
- **UV-K5 custom firmware** — Egzumer,
  https://github.com/egzumer/uv-k5-firmware-custom
- **X4N4X / uv-k1-k5v3-firmware-custom** — PY32F071 port, drivers and build
  system, https://github.com/armel/uv-k1-k5v3-firmware-custom

Licensed under the **Apache License 2.0**, the same license as the upstream
projects. See `LICENSE` and `NOTICE`.

Experimental firmware — use at your own risk and follow your local radio
regulations.

---

## Русский

**Статус: в работе.** Прошивка собирается и даёт готовый образ; одна из
ранних сборок была проверена на реальном радио — она загрузилась и нарисовала
главный экран. Текущие сборки на железе ещё не перепроверялись, поэтому
относитесь к ним как к экспериментальным.

Это неофициальный порт прошивки **CEC**
([phdlee/uvk5cec](https://github.com/phdlee/uvk5cec), автор KD8CEC, изначально
для UV-K5 V1) на **Quansheng UV-K1 / UV-K5 V3**, где вместо DP32G030 стоит
Puya PY32F071.

Слой PY32F071, система сборки и PY32-драйверы взяты из прошивки **X4N4X**
([uv-k1-k5v3-firmware-custom](https://github.com/armel/uv-k1-k5v3-firmware-custom)).

## Текущее состояние

Проверено:

- сборка под PY32F071 проходит: 69 008 байт, 57 % от 118 КБ флеша,
  8 000 байт RAM (49 %);
- сборка детерминированная (чистая пересборка даёт тот же образ байт в байт);
- одна ранняя сборка загрузилась на железе, инициализировала дисплей ST7565 и
  показала главный экран (две строки VFO).

Реализовано, но **на железе ещё не проверено**:

- измерение и калибровка напряжения аккумулятора;
- приём и передача BK4819, звуковой тракт;
- сохранение настроек в SPI-флеше;
- цифровые режимы (APRS / CW / RTTY / SSTV / FT8) и их таймер.

## Что изменено при портировании

Прикладной код CEC сохранён; всё, что обращалось к регистрам DP32G030,
переписано под PY32:

- `board.c` — распиновка, клавиатура, дисплей, BK4819, SPI-флеш, подсветка, АЦП;
- `driver/adc.c` — API АЦП CEC поверх ADC1 у PY32;
- `driver/systick.c` — SysTick теперь даёт 10-мс тик планировщика CEC;
- `driver/uart.c` / `app/uart.c` — индекс записи DMA берётся из канала DMA
  PY32 вместо `DMA_CH0->ST`;
- `cectimer.c` — таймер цифровых режимов CEC работает на TIM1 (база 1 МГц);
- `driver/aes.c` — переносимый программный AES-128-CBC (периферии AES у PY32
  нет), проверен по вектору NIST SP 800-38A;
- `driver/eeprom_compat.c` — адреса EEPROM CEC транслируются в флеш PY25Q16;
  окно калибровки (0x1E00..0x1FFF) перенаправлено в сектор калибровки по
  физическому адресу 0x010000;
- `settings.c` — первичная инициализация по 8-байтному маркеру в свободном
  секторе: стирает чужие каналы памяти и записывает заводские настройки CEC
  (145.000 / 145.500 / 433.000 / 433.200 / 433.500 МГц);
- включён полный набор функций оригинального CEC (`ENABLE_UART`, `ENABLE_VOX`,
  `ENABLE_FLASHLIGHT`, `ENABLE_AM_FIX`, `ENABLE_RSSI_BAR`, `ENABLE_AUDIO_BAR`,
  `ENABLE_WIDE_RX`, `ENABLE_CEC_APRS/CAT/CWTX/CW_DECODE/RTTY/SSTV/FT4_FT8` и др.).

Полный список изменений — в `PORTING.md`.

## Сборка

Нужен Docker (в образе уже есть тулчейн `arm-none-eabi`).

```bash
docker run --rm -v "$PWD":/src -w /src uvk1-uvk5v3 cmake --preset CEC
docker run --rm -v "$PWD":/src -w /src uvk1-uvk5v3 cmake --build build/CEC -j4
```

Результат: `build/CEC/cec.k1.bin` (сырой образ для 0x08000000).

Диагностическая сборка со стартовыми экранами — пресет `CECDiag`:

```bash
docker run --rm -v "$PWD":/src -w /src uvk1-uvk5v3 cmake --preset CECDiag
docker run --rm -v "$PWD":/src -w /src uvk1-uvk5v3 cmake --build build/CECDiag -j4
```

## Прошивка

`cec.k1.bin` заливается так же, как любая другая кастомная прошивка для
UV-K1/UV-K5 V3. При первом включении радио несколько секунд показывает
`CEC INIT / PLEASE WAIT`, пока перезаписываются настройки и каналы.

> **Внимание.** Первичная инициализация перезаписывает первые ~8 КБ SPI-флеша,
> где другие прошивки (X4N4X, Delta и т.п.) хранят каналы памяти и настройки.
> Сектор калибровки (0x010000) и логотип загрузки не затрагиваются.

## Диагностическая сборка

`CECDiag` показывает четыре экрана и отмечает номер экрана бипами (1, 2, 3),
чтобы стадию загрузки можно было определить и без работающего дисплея:

1. аккумулятор: `ADC` (сырое), `V` (напряжение в 10 мВ), `L` (уровень),
   `C3` (делитель калибровки);
2. память/EEPROM: байты настроек, частоты первых трёх каналов, JEDEC-ID флеша;
3. радиотракт: регистры BK4819 0x3B/0x00, RSSI, частота приёма, клавиша/PTT;
4. live-монитор на 20 секунд.

## Чем можно помочь

Сейчас полезнее всего отчёт с реального радио:

- прошить `CECDiag` и записать числа с экранов 1–3;
- проверить приём, передачу, звук и сохранение настроек после выключения;
- открыть меню и проверить пункты цифровых режимов.

Отчёт с точным содержимым экранов сейчас ценнее патчей: большая часть
оставшейся работы — это проверка на железе.

## Авторы и лицензия

Проект является производной от нескольких open-source проектов:

- **CEC firmware** — KD8CEC, https://github.com/phdlee/uvk5cec
- **UV-K5 firmware** — Dual Tachyon,
  https://github.com/DualTachyon/uv-k5-firmware
- **UV-K5 custom firmware** — Egzumer,
  https://github.com/egzumer/uv-k5-firmware-custom
- **X4N4X / uv-k1-k5v3-firmware-custom** — порт на PY32F071, драйверы и система
  сборки, https://github.com/armel/uv-k1-k5v3-firmware-custom

Лицензия — **Apache License 2.0**, как и у исходных проектов. См. `LICENSE` и
`NOTICE`.

Экспериментальная прошивка — используйте на свой страх и риск и соблюдайте
местные правила радиосвязи.

---

## Українська

**Статус: у роботі.** Прошивка збирається й дає готовий образ; одна з ранніх
збірок була перевірена на реальному радіо — вона завантажилась і намалювала
головний екран. Поточні збірки на залізі ще не перевірялися, тому ставтеся до
них як до експериментальних.

Це неофіційний порт прошивки **CEC**
([phdlee/uvk5cec](https://github.com/phdlee/uvk5cec), автор KD8CEC, спочатку
для UV-K5 V1) на **Quansheng UV-K1 / UV-K5 V3**, де замість DP32G030 стоїть
Puya PY32F071.

Шар PY32F071, система збирання та PY32-драйвери взяті з прошивки **X4N4X**
([uv-k1-k5v3-firmware-custom](https://github.com/armel/uv-k1-k5v3-firmware-custom)).

## Поточний стан

Перевірено:

- збирання під PY32F071 проходить: 69 008 байтів, 57 % від 118 КБ флешу,
  8 000 байтів RAM (49 %);
- збирання детерміноване (чисте перезбирання дає той самий образ байт у байт);
- одна рання збірка завантажилась на залізі, ініціалізувала дисплей ST7565 і
  показала головний екран (два рядки VFO).

Реалізовано, але **на залізі ще не перевірено**:

- вимірювання та калібрування напруги акумулятора;
- приймання й передавання BK4819, звуковий тракт;
- збереження налаштувань у SPI-флеші;
- цифрові режими (APRS / CW / RTTY / SSTV / FT8) та їхній таймер.

## Що змінено під час портування

Прикладний код CEC збережено; усе, що зверталося до регістрів DP32G030,
переписано під PY32:

- `board.c` — розпіновка, клавіатура, дисплей, BK4819, SPI-флеш, підсвітка, АЦП;
- `driver/adc.c` — API АЦП CEC поверх ADC1 у PY32;
- `driver/systick.c` — SysTick тепер дає 10-мс тік планувальника CEC;
- `driver/uart.c` / `app/uart.c` — індекс запису DMA береться з каналу DMA PY32
  замість `DMA_CH0->ST`;
- `cectimer.c` — таймер цифрових режимів CEC працює на TIM1 (база 1 МГц);
- `driver/aes.c` — переносний програмний AES-128-CBC (периферії AES у PY32
  немає), перевірено за вектором NIST SP 800-38A;
- `driver/eeprom_compat.c` — адреси EEPROM CEC транслюються у флеш PY25Q16;
  вікно калібрування (0x1E00..0x1FFF) перенаправлено в сектор калібрування за
  фізичною адресою 0x010000;
- `settings.c` — первинна ініціалізація за 8-байтним маркером у вільному
  секторі: стирає чужі канали пам'яті й записує заводські налаштування CEC
  (145.000 / 145.500 / 433.000 / 433.200 / 433.500 МГц);
- увімкнено повний набір функцій оригінального CEC (`ENABLE_UART`, `ENABLE_VOX`,
  `ENABLE_FLASHLIGHT`, `ENABLE_AM_FIX`, `ENABLE_RSSI_BAR`, `ENABLE_AUDIO_BAR`,
  `ENABLE_WIDE_RX`, `ENABLE_CEC_APRS/CAT/CWTX/CW_DECODE/RTTY/SSTV/FT4_FT8` тощо).

Повний перелік змін — у `PORTING.md`.

## Збирання

Потрібен Docker (в образі вже є тулчейн `arm-none-eabi`).

```bash
docker run --rm -v "$PWD":/src -w /src uvk1-uvk5v3 cmake --preset CEC
docker run --rm -v "$PWD":/src -w /src uvk1-uvk5v3 cmake --build build/CEC -j4
```

Результат: `build/CEC/cec.k1.bin` (сирий образ для 0x08000000).

Діагностична збірка зі стартовими екранами — пресет `CECDiag`:

```bash
docker run --rm -v "$PWD":/src -w /src uvk1-uvk5v3 cmake --preset CECDiag
docker run --rm -v "$PWD":/src -w /src uvk1-uvk5v3 cmake --build build/CECDiag -j4
```

## Прошивання

`cec.k1.bin` заливається так само, як будь-яка інша кастомна прошивка для
UV-K1/UV-K5 V3. Під час першого вмикання радіо кілька секунд показує
`CEC INIT / PLEASE WAIT`, поки перезаписуються налаштування й канали.

> **Увага.** Первинна ініціалізація перезаписує перші ~8 КБ SPI-флешу, де інші
> прошивки (X4N4X, Delta тощо) тримають канали пам'яті й налаштування. Сектор
> калібрування (0x010000) і логотип завантаження не зачіпаються.

## Діагностична збірка

`CECDiag` показує чотири екрани й позначає номер екрана біпами (1, 2, 3), щоб
стадію завантаження можна було визначити й без працюючого дисплея:

1. акумулятор: `ADC` (сире), `V` (напруга в 10 мВ), `L` (рівень),
   `C3` (дільник калібрування);
2. пам'ять/EEPROM: байти налаштувань, частоти перших трьох каналів, JEDEC-ID
   флешу;
3. радіотракт: регістри BK4819 0x3B/0x00, RSSI, частота приймання, клавіша/PTT;
4. live-монітор на 20 секунд.

## Чим можна допомогти

Зараз найкорисніше — звіт із реального радіо:

- прошити `CECDiag` і записати числа з екранів 1–3;
- перевірити приймання, передавання, звук і збереження налаштувань після
  вимикання;
- відкрити меню й перевірити пункти цифрових режимів.

Звіт з точним вмістом екранів зараз цінніший за патчі: більша частина
залишкової роботи — це перевірка на залізі.

## Автори та ліцензія

Проєкт є похідним від кількох open-source проєктів:

- **CEC firmware** — KD8CEC, https://github.com/phdlee/uvk5cec
- **UV-K5 firmware** — Dual Tachyon,
  https://github.com/DualTachyon/uv-k5-firmware
- **UV-K5 custom firmware** — Egzumer,
  https://github.com/egzumer/uv-k5-firmware-custom
- **X4N4X / uv-k1-k5v3-firmware-custom** — порт на PY32F071, драйвери й система
  збирання, https://github.com/armel/uv-k1-k5v3-firmware-custom

Ліцензія — **Apache License 2.0**, як і в початкових проєктів. Див. `LICENSE`
та `NOTICE`.

Експериментальна прошивка — використовуйте на власний розсуд і дотримуйтеся
місцевих правил радіозв'язку.

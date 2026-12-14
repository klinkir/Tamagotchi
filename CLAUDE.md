# Tamagotchi: карманная приставка на ESP32-P4

Самодельная приставка-тамагочи с набором мини-игр. Код на C++ (Arduino), сборка через PlatformIO.
Основная плата: Waveshare ESP32-P4-WIFI6 rev 3 (32 МБ Flash, 32 МБ PSRAM), экран ILI9341 320×240 по SPI.
Раньше проект работал на ESP32-S3, эта среда осталась для старого симулятора и host-тестов.

Общение с владельцем проекта и документация ведутся на русском языке.

## Устройство

- Экран ожидания (спящий пёс, глаза открываются кнопками A и B), затем меню игр.
- Игры: **Pour Time** (гусь-бармен наливает напиток), **Flappy CATO**, **Night Visitors**
  (ночные гости у окошка, смены и отчёт), **Lift Rush** (лифт и выдры), **Snack Dash**,
  комната наград. Системное меню: громкость, mute, Standby, Save & sleep.
- В разработке: **игра про робота** (`lib/robots/`), глава 1 с комнатами street, lift,
  counterweights и stairs (`rb_room_cradle.cpp` пока пустой). Ресурсы лежат в пакете `sdcard/tamagotchi/robots/ch1.pak`.
- Управление: крестовина, A (подтвердить), B (назад), MENU, POWER, крутилка AS5600, акселерометр MPU6050.
  Звук идёт через встроенный кодек ES8311. Распиновка: `HARDWARE_P4_RU.md` и `include/board_pins.h`.

## Где что лежит

| Путь | Что там |
|---|---|
| `src/main.cpp` | точка входа и главный цикл |
| `include/*.h` | вся логика игр и сгенерированная графика: `*_game.h`/`*_core.h` для логики, `*_art.h`/`*_audio.h` для данных |
| `include/game_open.h` | анимации открытия игр из меню (Pour Time: экран заливает пиво, Lift Rush: складная решётка лифта, Night Visitors: железная штора, остальные: двери). Рисуются поверх кадра при выводе на экран (`p4_display.h`, в эмуляторе окно), сами игры их не знают |
| `lib/robots/src/` | игра про робота (`rb_*`), один и тот же код для приставки и для ПК |
| `desktop/robots/` | ПК-версия игры про робота для Windows (`build.ps1`, автотест) |
| `desktop/emulator/` | эмулятор приставки для Windows: прошивка из `src/main.cpp` с заглушками железа ESP32-P4 (`build.ps1` собирает exe и ZIP) |
| `scripts/build_*.py` | превращают картинки и звуки из `assets/` в заголовки `include/*_art.h`/`*_audio.h` |
| `scripts/robots/build_pack.py` | собирает `ch1.pak` из `assets/robots/art/` |
| `scripts/export_resources.py` | собирает файлы `.tgr` для microSD (`sdcard/tamagotchi/`) |
| `assets/`, `game_ready/` | исходная графика и звук |
| `firmware/<среда>/` | готовые прошивки, их копирует туда `scripts/export_p4.py` после сборки |
| `docs/` | сайт установки прошивки (GitHub Pages); публикует `scripts/publish_firmware.py` |
| `sim-p4/` | симулятор Wokwi для ESP32-P4 (основной) |
| `diagram.json`, `wokwi.toml` в корне | старый симулятор ESP32-S3, сейчас не запускается |
| `test/host/` | host-тесты с заглушками Arduino и Adafruit (`run.py`) |

Не редактируй сгенерированные `include/*_art.h`, `*_audio.h` и `.pak` руками:
меняй исходник в `assets/` и перезапускай соответствующий `scripts/build_*.py`.

## Сборка

Среды PlatformIO (`platformio.ini`):

- `esp32-p4-wifi6-r3`: плата rev 3, основная. `pio run -e esp32-p4-wifi6-r3 -j 1`
- `esp32-p4-wifi6`: ранние ревизии P4 (`default_envs`).
- `esp32-p4-wokwi`: прошивка для симулятора с флагом `WOKWI_SIM`. `pio run -e esp32-p4-wokwi -j 1`,
  затем открыть `sim-p4/diagram.json` в VS Code и запустить Wokwi.
- `esp32-s3-devkitc-1`: старая плата, нужна для host-тестов (оттуда берётся Adafruit GFX).

Собирай в один поток (`-j 1`), иначе компилятору не хватает памяти.

ПК-версия игры про робота (нужны g++ MinGW-w64 и Python с Pillow и numpy):
`powershell -ExecutionPolicy Bypass -File desktop\robots\build.ps1 -Run`

Эмулятор всей приставки (нужен только g++ MinGW-w64, например WinLibs из winget):
`powershell -ExecutionPolicy Bypass -File desktop\emulator\build.ps1 -Run`. Готовый архив для раздачи:
`desktop\emulator\build\Tamagotchi-Emulator.zip`.

Публикация прошивки на сайт: сначала собрать `esp32-p4-wifi6-r3`, затем
`python scripts/publish_firmware.py -m "Что нового: ..."` (с `--push` скрипт ещё и отправит на GitHub).
Скрипт ищет `boot_app0.bin` в `C:\.platformio\...`: на другом компьютере путь может отличаться.

## Проверки

- Host-тесты: `python3 test/host/run.py`. Нужны g++ и библиотеки PlatformIO из сборки `esp32-s3-devkitc-1`;
  рассчитаны на Linux и macOS (sanitizers).
- Игра про робота: `desktop/robots/autotest.sh "<сценарий>" [кадры]` сохраняет кадры в `desktop/robots/build/shots/`.
- Эмулятор: `Tamagotchi.exe --script <файл>` проигрывает сценарий (`wait мс`, `press A`, `hold E мс`, `shot имя`, `quit`)
  и сохраняет снимки экрана (BMP) рядом со сценарием; окно при этом свёрнуто.
- В Wokwi нет звука, microSD и AS5600 (его заменяет ручка KY-040). Скорость кадров в симуляторе не равна скорости на плате.

## Правила работы

- Ветка по умолчанию `main`. Владелец работает с проектом на нескольких компьютерах:
  в начале работы делай `git pull`, в конце предлагай закоммитить и отправить изменения.
- Владелец уверенно не работает в терминале: команды запускай сам, а ему давай короткие пошаговые инструкции.
- Каждую готовую видимую деталь сразу показывай в эмуляторе: пересобери его (`desktop\emulator\build.ps1`),
  сам проверь по кадрам через `--script` и пришли `desktop\emulator\build\Tamagotchi-Emulator.zip`.
  К архиву напиши, в какой игре и какими клавишами смотреть изменение. Не копи несколько изменений до конца задачи.
- Скрипты `scripts/build_*.py` требуют Python с Pillow и numpy. На Windows команда `python` бывает заглушкой
  Microsoft Store: тогда запускай Python по полному пути.
- Изменения от 14.12.2026 (анимации открытия игр в `game_open.h`, правки в `p4_display.h`, `games_menu.h`,
  `lift_core.h` и в окошке Night Visitors) проверены только в эмуляторе. Прошивку с ними для платы ещё не собирали:
  на компьютере с PlatformIO собери `esp32-p4-wifi6-r3` и проверь на плате, особенно вывод на экран в `p4_display.h`.
  После проверки убери этот пункт.
- Прошивки (`*.bin`, `*.elf`) и картинки помечены в `.gitattributes` как бинарные, не меняй им переводы строк.
- Есть невлитая ветка `origin/codex/idle-lock-screen` (экран блокировки и настройка часов, от 23.11.2026).
- Подробности по играм и железу: `README_RU.md` (Pour Time и симулятор), `NIGHT_VISITORS_RU.md`,
  `ESP32_P4_RU.md`, `HARDWARE_P4_RU.md`, `desktop/robots/README.md`.
- Обновляй этот файл, когда меняется структура проекта, способ сборки или появляется новая игра.

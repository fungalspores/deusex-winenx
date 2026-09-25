# Deus Ex on Nintendo Switch (Wine-NX)

[English](#english) · [Русский](#русский)

Deus Ex (Game of the Year, 1.112fm) running on a modded Nintendo Switch through
[Wine-NX](https://github.com/danfromtico/wine-nx), with real gamepad controls from the
[DXController](https://github.com/dsgls/DXController) mod, about 30 fps, the Russian
text translation, and HOME menu icons that start the game directly. This repository
is the overlay only: **no game files**. You need your own PC copy of Deus Ex (GOG).

![status](https://img.shields.io/badge/status-playable-brightgreen)

---

## English

### What you get

- **DXController 1.6.1**: the game reads the Switch pad as a controller, with sticks,
  triggers, weapon and augmentation wheels and pad navigation in every menu, instead
  of mouse and keys. It is built into the pack, with the fixes it needs to run on
  Wine-NX.
- `deusex-setup.exe`, run once on the console. It fixes `Fire.dll` (otherwise the game
  crashes loading Liberty Island), prepares the Russian package for the mod, writes the
  settings (Direct3D 9 through DXVK, fullscreen 960×540 stretched to the screen,
  buttons as labelled on the Switch). It works on your own game files and keeps the
  originals as `NAME.orig`. (It also registers DirectSound, which Wine-NX has done by
  itself since Test Build 4.)
- DXVK's `d3d9.dll` next to the game, and a `dxvk.conf` that shows frames without
  waiting for the screen's refresh.
- One NSP: **Deus Ex**, which starts the game in Wine-NX without its menu. The setup
  program is no longer a second icon: the screen before the game
  ([winenx-start](https://github.com/fungalspores/winenx-start)) runs it when the game
  has not been set up yet, and opens the game's settings on **+**.

About 30 fps on Liberty Island on the author's console, overclocked: CPU 1683 MHz,
GPU 537 MHz, RAM 2333 MHz. The log of the last run is `switch/wine/logs/deusex.log`.

### Requirements

- A Switch with Atmosphère **1.8.0+** and sigpatches (for the NSPs).
- [Wine-NX Test Build 4](https://github.com/danfromtico/autorun/releases/tag/test-build-4)
  (Autorun). It also runs on the older builds: DXVK comes with the pack.
- **Deus Ex: Game of the Year Edition from GOG** (1.112fm), installed. The setup
  program recognises its files by checksum. For another version it leaves `Fire.dll`
  as it is, and the game will crash on Liberty Island.
- Russian (optional): a copy with Alexander Shevchenko's text translation (the `.rut`
  files in `System`). Without it the game is in English. The voices are English either
  way.

### Install

1. Copy Wine-NX Test Build 4's `switch` folder to the SD card root.
2. Copy `wine-nx-start.nro` from
   [winenx-start](https://github.com/fungalspores/winenx-start) to `sdmc:/switch/wine/`:
   the screen the icon opens before the game, and what runs the setup below.
3. Copy your installed game (the folder with `System`, `Maps`, `Textures`…) to
   `sdmc:/switch/wine/drive_c/deusex/`.
4. Copy `release/switch` from this repository over the card, **replacing files**.
5. Install the NSP from `release/` (DBI, sphaira, Tinfoil).
6. Start **Deus Ex**. The first time, the screen sees that the game has not been set up
   — no `Fire.dll.orig` beside it — and runs `deusex-setup.exe` instead: wait for
   "Setup done", press A, then start the same icon again and play.

In the game's Settings → Controller you can set the stick deadzone, look sensitivity
and inverted look. The mod's author recommends turning on "Toggle Crouch".

### Controls

| Switch | In game | In menus |
|---|---|---|
| Left stick | move | — |
| Right stick | look | — |
| ZR | fire | — |
| ZL | scope / laser | — |
| A | jump | confirm |
| B | reload | back |
| X | use / interact | — |
| Y | change ammo | — |
| L | inventory, weapon wheel | previous tab |
| R | augmentation wheel | next tab |
| − | inventory / persona screens | — |
| + | main menu | — |
| L3 | crouch | — |
| D-pad ↑ ← → ↓ | belt slots 1, 2, 3, 4 | move the selection |

In the inventory, A equips or uses the item and Y moves it (D-pad to place, A to put it
down, B to cancel). X puts the item on the belt, L3 changes its ammo and R3 drops it.

### Build from source

```sh
sh tools/fetch_components.sh             # Wine-NX Test Build 4 and DXController 1.6.1 into components/
# put msvcp140.dll and vcruntime140.dll (x86, 14.x) into components/vc2022/
sh tools/build_win32.sh                  # deusex-setup.exe (llvm-mingw)
pip install cryptography pillow lz4
python3 tools/make_icon.py               # icons from the manual cover (game/Manual, macOS)
python3 nsp/build_nsp.py --game deusex   # both NSPs; header_key from ~/.switch/prod.keys
python3 tools/make_pack.py --overlay release   # the pack's files into release/switch/...
```

`tools/build_win32.sh` downloads llvm-mingw 20260505 if `LLVM_MINGW` is not set. With
the game in `game/`, `python3 tools/make_pack.py` builds the whole game folder with
every change applied on the computer (the Python versions of what the setup program
does), and `tools/build_win32.sh` then checks the setup program's C code against it.
The NSP builder needs your own `prod.keys`; it only uses `header_key`.

### How it was made

Each problem, what caused it and the fix, in the order they showed up.

1. **Missing Visual C++ runtimes.** GOG's launcher (Kentie's Deus Exe) needs the 2012
   runtime (`msvcr110`, `msvcp110`), and DXController's build of it needs the 2015–2022
   one (`msvcp140`, `vcruntime140`). Wine-NX has neither. Fix: Microsoft's DLLs next to
   the exe.
2. **The launcher's options window on every start, and settings that did not stick.**
   The launcher treats `FirstRun` below 1100 as a first start: it switches the renderer
   back to the old D3DDrv and shows its window. By default it also keeps the settings,
   logs and saves in `Documents\Deus Ex` and prefers its copies there. Fix:
   `FirstRun=1100` and the arguments `-skipdialog -localdata`, in `deusex.args.txt`.
3. **`Can't find BoolProperty DeusEx.DeusExPlayer.bGamepadRBHeld`.** With the Russian
   translation, `Language=rut`, and the engine then loads `DeusEx.rut_u` in place of
   `DeusEx.u`. The translation's copy is the stock package, so the mod's
   `DXController.u` could not link to it. The two differ only in the strings of two
   objects: the InfoLink speaker names, and the drone's "Reconstruction will be complete
   in N seconds". Fix: `DeusEx.rut_u` is rebuilt from the mod's `DeusEx.u`. The 18
   property tags of `DataLinkPlay` are walked side by side, taking the name numbers
   from the mod's package and everything else from the translation.
4. **The pad still worked as a mouse and keys.** SDL 3.4's Windows joystick driver
   creates DirectInput8 through `CoCreateInstance`. Wine-NX does not register that
   class, so the driver failed to start and took XInput down with it.
   `SDL_JOYSTICK_DIRECTINPUT=0` cannot be set, because Wine-NX's environment is fixed.
   Fix: the four places in `SDL3.dll` that read that hint default to false (4 bytes).
   Once the mod polls XInput, Wine-NX stops sending keys from the pad by itself.
5. **Buttons by Xbox position.** The mod binds the face buttons by position (bottom =
   A), and Wine-NX hands XInput the Switch pad the same way. Fix:
   `[DXController.GamepadButtonMap] a=Joy2 b=Joy1 x=Joy4 y=Joy3`, so A, B, X and Y do
   what their Switch labels say.
6. **A crash loading Liberty Island.** `Fire.dll` draws water and fire with x86 loops
   that rewrite their own instructions: buffer addresses for each texture, and loop
   bounds for each row. Wine-NX's Box64 translates guest code once and checks it again
   only after `FlushInstructionCache`. So the loops kept the menu's texture addresses
   and wrote into freed memory. Fix: every call into the eight rewritten routines goes
   through a thunk that calls `FlushInstructionCache` first (a new section and a
   `KERNEL32` import), and the two per-row bounds moved into variables. Checked in the
   Unicorn x86 emulator against the original DLL: 480 fire and water calls left memory
   byte-identical, and no code ran after being changed without a flush (the original:
   about 100,000 times).
7. **9–15 fps.** Wine-NX's sampling profiler showed Wine's own `wined3d` drawing the
   game, with its thread spinning in `Sleep`. `D3D9Drv` loads d3d9 with
   `LoadLibraryA`, which looks in the exe's folder and then `system32`, so the
   `C:\dxvk` path set by `d3d9=dxvk` was never reached. Fix: DXVK's `d3d9.dll` next to
   the exe.
8. **No game files in the release.** `Fire.dll`, `DeusEx.rut_u` and the ini files are
   changed on the console by `deusex-setup.exe`, from the player's own copy. Every input
   and every result is checked by SHA-256 against the files that were tested on the
   console. The setup program's C code is tested on a computer against the Python tools:
   byte-identical results, including 500 random ini files.
9. **HOME icons.** The same NSP builder as the
   [Condemned pack](https://github.com/fungalspores/condemned-winenx). `deusex.exe` is
   relocatable, so its forwarder uses the usual 39-bit address space and gets the
   process's full memory.
10. **Too dark.** Deus Ex sets its brightness with a Direct3D 9 gamma ramp, and DXVK
    applies one only to a fullscreen swapchain (`d3d9_swapchain.cpp`, `SetGammaRamp`).
    DXController's launcher starts in a borderless window by default. Fix:
    `[DeusExe] BorderlessFullscreenWindow=False` and `StartupFullscreen=True`.
11. **16–18 fps, with the main thread idle half the time.** The runtime log showed
    `hid.dll` loaded and unloaded once per frame. SDL's HIDAPI joystick driver asks for
    the HID device change count on every pad update, and while hidapi is not running
    that call tries to start it. hidapi needs `cfgmgr32.dll`, which Wine-NX does not
    have, so every frame searched each DLL folder on the SD card for it and gave up.
    Fix: in `SDL3.dll`, `SDL_hid_device_change_count` returns 0 while hidapi is not
    running, instead of starting it again (5 bytes; SDL still tries once, when it
    starts). Now 26–40 fps, and the main thread is busy all the time.
12. **Frames held to 30 or 20.** At 30–40 fps, waiting for the 60 Hz refresh held each
    frame to the next one. Fix: `d3d9.presentInterval = 0` in `dxvk.conf`. No tearing
    was seen on the console.
13. **A small interface.** Deus Ex scales its interface only by whole multiples of 640×480
    (`XRootWindow.hMultiplier`, an `int`): x1 at 1280×720 is small, and x2 (the
    launcher's `GUIScalingFix`) leaves 640×360, which cuts the 640×480 inventory and
    menu screens. Wine-NX's win32u emulates display modes below 1280×720 and stretches
    them to the screen. Fix: fullscreen 960×540. The interface is a third larger, every
    screen fits, and the frame rate is the same (the game is CPU-bound).

### Repository

| Path | What |
|---|---|
| `tools/src/deusex_setup` | The setup program (C, no C runtime): `deusex_setup_core.h` (checksums, the `Fire.dll` fix, the Russian package, ini files), `deusex_setup.c` (Win32), `test_core.c` (checks on a computer) |
| `tools/fire_smc.py` | The `Fire.dll` fix in Python (the reference) |
| `tools/make_pack.py` | The pack's files (`--overlay`), or the whole game folder for testing; the Russian package and the `SDL3.dll` changes |
| `tools/make_icon.py` | NSP icons from the manual cover |
| `tools/build_win32.sh` | Builds `deusex-setup.exe` with llvm-mingw |
| `tools/fetch_components.sh` | Wine-NX Test Build 4 and DXController 1.6.1 |
| `nsp/build_nsp.py` | The NSP builder (sphaira's `owo.cpp` in Python) |
| `release/` | The pack's files and both NSPs |
| `LICENSE` | GPL-3.0 |

### Licence and credits

The pack is **GPL-3.0**, see [LICENSE](LICENSE). It carries DXController's files
(GPL-3.0), and `nsp/build_nsp.py` is a port of sphaira's `owo.cpp` (GPL-3.0). Parts
keep their own terms:

- `release/…/SDL3.dll` is SDL 3.4.14 from the mod (**zlib**), with 9 bytes changed.
- `release/…/d3d9.dll` is DXVK (**zlib**) as shipped with Wine-NX.
- `release/…/msvcp140.dll`, `vcruntime140.dll` are Microsoft's Visual C++
  redistributable.
- The NSPs in `release/` contain sphaira's nx-hbloader forwarder (**ISC**).

DXController by dsgls, built on Kentie's Deus Exe · Wine-NX and mesa-switch by
danfromtico · Chris Dohnal's Direct3D 9 renderer (in the game) · the Russian
translation (c) 2000–2006 Alexander Shevchenko · sphaira by ITotalJustice · Wine ·
Box64 · DXVK · SDL · Mesa · Unicorn and Capstone (checks) · Deus Ex by Ion Storm,
published by Eidos Interactive.

### Support the work

The pack is free and always will be. If it earned it:

- **Boosty**: <https://boosty.to/fspores>
- **USDT (TRC-20 only)**: `TZ5kQSx4HSe8GWr9SfVunYJDofcGLtPWZ7`
- **Channel**: <https://t.me/fspores>

---

## Русский

### Что это

Deus Ex (издание «Игра года», 1.112fm) на прошитой Nintendo Switch через
[Wine-NX](https://github.com/danfromtico/wine-nx): настоящее управление с геймпада через
мод [DXController](https://github.com/dsgls/DXController), около 30 кадров в секунду,
русский перевод текста и иконки на главном экране, которые сразу запускают игру. В
репозитории только оверлей, **файлов игры нет**. Нужна своя PC-копия Deus Ex (GOG).

- **DXController 1.6.1**: игра видит пад Switch как контроллер. Работают стики, курки,
  колёса оружия и аугментаций, а во всех меню можно управлять с пада, без эмуляции
  мыши и клавиатуры. Мод встроен в пак вместе с исправлениями, без которых он не
  работает в Wine-NX.
- `deusex-setup.exe`, запускается один раз на консоли. Он:
  - исправляет `Fire.dll` (иначе игра падает при загрузке острова Свободы);
  - готовит русский пакет для мода;
  - записывает настройки: Direct3D 9 через DXVK, полный экран 960×540 (растягивается на
    весь экран), кнопки как подписаны на Switch;
  - регистрирует DirectSound (начиная с Test Build 4 это делает и сам Wine-NX).

  Работает с вашими файлами игры, оригиналы сохраняет как `NAME.orig`.
- `d3d9.dll` из DXVK рядом с игрой и `dxvk.conf`, с которым кадры не ждут обновления
  экрана.
- Один NSP: **Deus Ex** — запускает игру в Wine-NX без его меню. Программа настройки
  больше не второй значок: экран перед игрой
  ([winenx-start](https://github.com/fungalspores/winenx-start)) сам её запускает,
  если игра ещё не настроена, и по **+** открывает настройки игры.

На острове Свободы у автора около 30 кадров в секунду, с разгоном: CPU 1683 МГц,
GPU 537 МГц, RAM 2333 МГц. Лог последнего запуска — `switch/wine/logs/deusex.log`.

### Что нужно

- Switch с Atmosphère **1.8.0+** и sigpatches (для NSP).
- [Wine-NX Test Build 4](https://github.com/danfromtico/autorun/releases/tag/test-build-4)
  (Autorun). Игра работает и на старых сборках: DXVK идёт в паке.
- Установленная **Deus Ex: Game of the Year Edition из GOG** (1.112fm). Программа
  настройки узнаёт её файлы по контрольным суммам. С другой версией `Fire.dll` останется
  как есть, и игра упадёт на острове Свободы.
- Русский язык (необязательно): копия с переводом текста Александра Шевченко (файлы
  `.rut` в `System`). Без него игра на английском. Озвучка в любом случае английская.

### Установка

1. Скопируйте папку `switch` из Wine-NX Test Build 4 в корень карты.
2. Положите `wine-nx-start.nro` из
   [winenx-start](https://github.com/fungalspores/winenx-start) в `sdmc:/switch/wine/` —
   это экран перед игрой, он же запускает настройку из пункта 6.
3. Скопируйте установленную игру (папку с `System`, `Maps`, `Textures`…) в
   `sdmc:/switch/wine/drive_c/deusex/`.
4. Скопируйте `release/switch` из репозитория на карту **с заменой**.
5. Установите NSP из `release/` (DBI, sphaira, Tinfoil).
6. Запускайте **Deus Ex**. В первый раз экран увидит, что игра ещё не настроена (рядом
   нет `Fire.dll.orig`), и запустит `deusex-setup.exe`: дождитесь окна «Настройка
   завершена», нажмите A, потом откройте тот же значок ещё раз — и играйте.

В разделе мода Settings → Controller (он на английском) настраиваются мёртвая зона
стиков, чувствительность обзора и инверсия. Автор мода советует включить в настройках
управления Toggle Crouch — приседание переключением.

### Управление

| Switch | В игре | В меню |
|---|---|---|
| Левый стик | ходьба | — |
| Правый стик | обзор | — |
| ZR | огонь | — |
| ZL | прицел / лазер | — |
| A | прыжок | выбрать |
| B | перезарядка | назад |
| X | использовать | — |
| Y | сменить патроны | — |
| L | инвентарь, колесо оружия | вкладка назад |
| R | колесо аугментаций | вкладка вперёд |
| − | инвентарь / экраны персонажа | — |
| + | главное меню | — |
| L3 | присесть | — |
| Крестовина ↑ ← → ↓ | ячейки пояса 1, 2, 3, 4 | выбор |

В инвентаре:
- A — надеть или использовать предмет;
- Y — переложить (крестовиной на место, A положить, B отмена);
- X — повесить на пояс;
- L3 — сменить патроны;
- R3 — выбросить.

### Сборка из исходников

Команды — в английском разделе выше. `tools/build_win32.sh` сам скачает llvm-mingw
20260505, если не задан `LLVM_MINGW`. Для NSP нужен свой `prod.keys` (используется
только `header_key`).

### Как это сделано

Проблемы в том порядке, в каком они встретились, их причины и решения.

1. **Нет библиотек Visual C++.** Лаунчеру GOG (Deus Exe от Kentie) нужна версия 2012
   (`msvcr110`, `msvcp110`), а его сборке из DXController — 2015–2022 (`msvcp140`,
   `vcruntime140`). В Wine-NX нет ни той, ни другой. Решение: DLL от Microsoft рядом с exe.
2. **Окно настроек лаунчера при каждом запуске, и настройки не сохранялись.** Лаунчер
   считает первым запуском `FirstRun` меньше 1100: возвращает старый рендерер D3DDrv и
   показывает своё окно. Ещё он по умолчанию хранит настройки, логи и сохранения в
   `Documents\Deus Ex` и берёт свои копии оттуда. Решение: `FirstRun=1100` и аргументы
   `-skipdialog -localdata` в `deusex.args.txt`.
3. **`Can't find BoolProperty DeusEx.DeusExPlayer.bGamepadRBHeld`.** С русским переводом
   стоит `Language=rut`, и движок грузит `DeusEx.rut_u` вместо `DeusEx.u`. Копия из
   перевода — это стандартный пакет, и `DXController.u` мода не мог к нему подключиться.
   Отличаются они только строками двух объектов: именами собеседников в Инфолинке и
   фразой дрона «Реконструирование завершится через N секунд». Решение: `DeusEx.rut_u`
   собирается из `DeusEx.u` мода. 18 свойств `DataLinkPlay` обходятся параллельно:
   номера имён берутся из пакета мода, всё остальное из перевода.
4. **Пад всё равно работал как мышь и клавиатура.** Windows-драйвер джойстиков SDL 3.4
   создаёт DirectInput8 через `CoCreateInstance`. В Wine-NX этот класс не
   зарегистрирован, драйвер не стартовал и отключал вместе с собой XInput. Задать
   `SDL_JOYSTICK_DIRECTINPUT=0` нельзя: окружение в Wine-NX фиксированное. Решение: в
   четырёх местах `SDL3.dll`, которые читают эту настройку, значение по умолчанию
   изменено на «выключено» (4 байта). Как только мод опрашивает XInput, Wine-NX сам
   перестаёт превращать кнопки в клавиши.
5. **Кнопки по расположению Xbox.** Мод назначает кнопки по положению (нижняя = A), и
   Wine-NX отдаёт XInput пад Switch так же. Решение:
   `[DXController.GamepadButtonMap] a=Joy2 b=Joy1 x=Joy4 y=Joy3`, и A, B, X, Y делают
   то, что на них написано.
6. **Падение при загрузке острова Свободы.** `Fire.dll` рисует воду и огонь циклами на
   x86, которые переписывают собственные инструкции: адреса буферов для каждой текстуры
   и границы для каждой строки. Box64 в Wine-NX транслирует код один раз и перепроверяет
   его только после `FlushInstructionCache`. Поэтому циклы работали с адресами текстур
   из меню и писали в освобождённую память. Решение: каждый вызов восьми
   переписываемых процедур идёт через переходник, который сначала вызывает
   `FlushInstructionCache` (новая секция и импорт из `KERNEL32`), а две построчные
   границы вынесены в переменные. Проверено в эмуляторе x86 Unicorn против оригинальной
   DLL: 480 вызовов огня и воды оставили память побайтно одинаковой, и ни разу не
   выполнился код, изменённый без сброса (у оригинала около 100 000 раз).
7. **9–15 кадров в секунду.** Профилировщик Wine-NX показал, что игру рисует `wined3d`
   от самого Wine, а его поток крутится в `Sleep`. `D3D9Drv` грузит d3d9 через
   `LoadLibraryA`, который ищет в папке exe и в `system32`, и путь `C:\dxvk` из настройки
   `d3d9=dxvk` просто не просматривался. Решение: `d3d9.dll` из DXVK рядом с exe.
8. **Файлов игры в релизе нет.** `Fire.dll`, `DeusEx.rut_u` и ini-файлы меняет на
   консоли `deusex-setup.exe`, из копии самого игрока. Каждый входной файл и каждый
   результат сверяется по SHA-256 с файлами, проверенными на консоли. Код программы на C
   проверен на компьютере против инструментов на Python: результаты побайтно одинаковые,
   в том числе на 500 случайных ini-файлах.
9. **Иконки на главном экране.** Тот же сборщик NSP, что и у
   [пака Condemned](https://github.com/fungalspores/condemned-winenx). `deusex.exe` можно
   грузить по любому адресу, поэтому форвардер использует обычное 39-битное адресное
   пространство и получает всю память процесса.
10. **Слишком темно.** Deus Ex задаёт яркость гамма-таблицей Direct3D 9, а DXVK
    применяет её только в полноэкранном режиме (`d3d9_swapchain.cpp`, `SetGammaRamp`).
    Лаунчер DXController по умолчанию открывает окно без рамки. Решение:
    `[DeusExe] BorderlessFullscreenWindow=False` и `StartupFullscreen=True`.
11. **16–18 кадров, и главный поток половину времени простаивает.** В логе Wine-NX
    `hid.dll` загружалась и выгружалась на каждом кадре. HIDAPI-драйвер джойстиков SDL
    при каждом опросе пада спрашивает счётчик изменений HID-устройств, и пока hidapi не
    запущен, этот вызов пытается его запустить. hidapi нужен `cfgmgr32.dll`, которого в
    Wine-NX нет, поэтому каждый кадр игра искала его во всех папках с DLL на SD-карте.
    Решение: в `SDL3.dll` функция `SDL_hid_device_change_count` возвращает 0, пока hidapi
    не запущен, и не запускает его заново (5 байт; при старте SDL одна попытка
    остаётся). Стало 26–40 кадров, главный поток занят всё время.
12. **Кадры прилипали к 30 или 20.** При 30–40 кадрах ожидание обновления экрана (60 Гц)
    задерживало каждый кадр до следующего. Решение: `d3d9.presentInterval = 0` в
    `dxvk.conf`. Разрывов картинки на консоли не видно.
13. **Мелкий интерфейс.** Deus Ex увеличивает интерфейс только целыми шагами от 640×480
    (`XRootWindow.hMultiplier` — целое число): x1 при 1280×720 мелко, а x2 (`GUIScalingFix`
    лаунчера) оставляет 640×360 и обрезает экраны инвентаря и меню, рассчитанные на
    640×480. win32u в Wine-NX эмулирует режимы экрана меньше 1280×720 и растягивает их на
    экран. Решение: полный экран 960×540. Интерфейс на треть крупнее, все экраны
    помещаются, а кадров столько же (игра упирается в процессор).

### Лицензия и благодарности

Пак распространяется под **GPL-3.0**, см. [LICENSE](LICENSE). В нём файлы DXController
(GPL-3.0), а `nsp/build_nsp.py` — перенос `owo.cpp` из sphaira (GPL-3.0). У частей свои
условия:

- `release/…/SDL3.dll` — SDL 3.4.14 из мода (**zlib**), изменено 9 байт.
- `release/…/d3d9.dll` — DXVK (**zlib**) из Wine-NX Test Build 2.
- `release/…/msvcp140.dll`, `vcruntime140.dll` — редистрибутив Visual C++ от Microsoft.
- NSP в `release/` содержат форвардер nx-hbloader из sphaira (**ISC**).

DXController — dsgls, на основе Deus Exe от Kentie · Wine-NX и mesa-switch — danfromtico ·
рендерер Direct3D 9 — Chris Dohnal (в игре) · русский перевод (c) 2000–2006 Александр
Шевченко · sphaira — ITotalJustice · Wine · Box64 · DXVK · SDL · Mesa · Unicorn и
Capstone (проверки) · Deus Ex — Ion Storm, издатель Eidos Interactive.

### Поддержать

Пак бесплатный и таким останется. Если пригодился:

- **Boosty**: <https://boosty.to/fspores>
- **USDT (только TRC-20)**: `TZ5kQSx4HSe8GWr9SfVunYJDofcGLtPWZ7`
- **Канал**: <https://t.me/fspores>

---

<sub>This is an independent, unofficial fan project, not affiliated with, endorsed by
or connected to Nintendo, the owners of Deus Ex or the authors of DXController; their
names and marks belong to their owners. It contains no game files. · Это независимый
неофициальный фанатский проект, не связанный с Nintendo, правообладателями Deus Ex и
авторами DXController; их названия и знаки принадлежат владельцам. Файлов игры в нём
нет.</sub>

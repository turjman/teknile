# EVRe Studio

by **teknile**

EVRe Studio is a desktop register tool for any device that speaks the **EVRe** register protocol, over **TCP** or a
**serial / USB CDC** port, or by **listening** to what another program says to a USB device. A JSON **device map**
tells it what the device holds. The Studio polls the registers
live, shows and decodes them, charts them like an oscilloscope, records them to CSV, writes them with safety
checks, and shares the device with other programs through a local API. It runs on **Windows** and **Linux**
(C++17, Qt 6), and as a phone app on **Android** (Qt Quick): the Registers, the Chart with cursors and Measure, the
Monitor and the Log, over a board on the phone's USB port or a device over TCP (STUDIO.md 25.6). Short tutorials with
pictures, in English and Arabic: [teknile.com/learn](https://teknile.com/learn/).

EVRe is a protocol of **teknile**.

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="../docs/assets/pictures/hero-chart-dark.png">
    <img src="../docs/assets/pictures/hero-chart-light.png" alt="EVRe Studio connected to the example device: the sidebar with a green Connected pill, the Chart tab with SUPPLY_V, SUPPLY_I, TEMPERATURE and the math line P in lanes, cursors A and B and the measurement table" width="900">
  </picture>
  <br>
  <em>The example device, connected: three registers and a math line in lanes, cursors A and B and what they measure.</em>
</p>

## A look at it

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="../docs/assets/pictures/registers-live-dark.png">
    <img src="../docs/assets/pictures/registers-live-light.png" alt="The Registers tab: the toolbar, then the table with Plot and Log ticks, addresses, live values with units, the info marks, rw with a warning sign on CONFIG and MOTOR_SPEED, and the groups; CONFIG selected" width="900">
  </picture>
  <br>
  <em>The Registers tab: live values with their units, Plot and Log ticks, decoded registers and the danger ones marked.</em>
</p>

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="../docs/assets/pictures/dump-tab-dark.png">
    <img src="../docs/assets/pictures/dump-tab-light.png" alt="The Dump tab: the card of the block at 0xD000, the request and the reply as strips of named fields (START, SLAVE, FUNCTION, OFFSET, COUNT, DATA, CRC, END), CRC OK in green, then the hex grid with the column offsets 00 to 0F over it and each register as a tinted chip, the decode list beside it; the mouse on a SUPPLY_V byte lights its chips and decode line, its column offset and its row address" width="900">
  </picture>
  <br>
  <em>The Dump tab: a block as the reply carries it, its frame broken into named fields, each register a chip in the hex grid.</em>
</p>

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="../docs/assets/pictures/trigger-dark.png">
    <img src="../docs/assets/pictures/trigger-light.png" alt="The trigger held on a rising crossing of ADC.I_LOAD: the trigger row, the dashed level line with its marker and tab, the T flag above the plot and Normal, triggered" width="900">
  </picture>
  <br>
  <em>The trigger, as on an oscilloscope: Normal, held on a rising crossing of a fast line.</em>
</p>

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="../docs/assets/pictures/map-editor-dark.png">
    <img src="../docs/assets/pictures/map-editor-light.png" alt="The Map editor: the register table edited in place, the toolbar, SUPPLY_V selected with its form and live value, the checks list" width="900">
  </picture>
  <br>
  <em>The Map editor: a map made or changed without touching JSON, with the device's live value beside the form.</em>
</p>

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="../docs/assets/pictures/arabic-chart-dark.png">
    <img src="../docs/assets/pictures/arabic-chart-light.png" alt="The Chart tab in Arabic with lanes, cursors and the measurement table; values with units read left to right" width="900">
  </picture>
  <br>
  <em>In Arabic: the controls mirrored, while the chart, its legend and the values read left to right.</em>
</p>

## Features

- **Links:** TCP (any EVRe-over-TCP server or gateway) or a serial / USB CDC port; slave address, answer timeout,
  pipelined requests (*In flight*), reconnect by itself. An optional login token is written to a login register
  the map declares.
- **Listen:** what another program says to a USB device, on a port that program holds, heard from the system's USB
  capture (USBPcap on Windows, usbmon on Linux; USB CDC and USB-UART bridges): the Monitor marks who said what, the table,
  the chart, the CSV and the Dump fill from its reads, and the Studio sends nothing. On Windows, USBPcap is installed once,
  and Windows asks for permission each time **Listen** is pressed.
- **Device check:** DEVICE_ID and STATUS are read at every connect; a warning when the map is for another device.
- **Several devices on one link:** a bus file (`evre-bus/1`) puts devices at their slave addresses on one link
  (RS-485, a gateway); their registers are named after them (`D1_SPEED`, `D2_STATUS`) in the table, chart, CSV and
  API; a device that stops answering goes offline without slowing the others. Broadcasts (slave 0) only where they
  mean the same to every device.
- **Register table:** live values with units, decoded bit fields and enum names, search and group filter, tooltips
  with the raw bytes and the value's age, a detail line for the selected register. A value that changes after
  holding still glows (with an arrow for a number's direction), values that are not refreshed turn grey.
- **Writes** only with *Allow writes* on. Registers marked `"danger"` ask first, a value that changed while you
  were editing asks first, and every write is read back: the table always shows what the device reports.
- **One value to several registers:** select several rw registers of one type (Ctrl-click, Shift-click), then the
  right-click menu, **F2** and **Enter**, or the quick-write panel. A dialog lists what each one holds and gets, **Cancel**
  is the default, and each is written and read back on its own.
- **Quick write** for the selected register: a value box with the map's range, its named and special values, a
  Default button, and its bits drawn as in a datasheet (click a bit or a field to change it, read-modify-write).
- **Map editor:** make a map from nothing or change one, without touching JSON (fast streams too, on Map settings'
  Streams page): a table edited in place, bulk
  edits, copy and paste between maps, undo and redo, value names and bit fields on a bit strip, limits, defaults,
  special values, notes, live checks, and a live preview of the device's value as it is being defined. A save
  changes the file only where it was edited, so hand-written maps keep their layout. Overlays (`"extends"`) change
  a base map in a small file of their own.
- **`evre` on the command line:** validate and export maps, and read, dump, watch, write or record (a fast stream) a
  device from a script or a CI job (`evre validate maps/*.json`, `evre watch --tcp host:1210 --map m.json SUPPLY_V`).
- **`evre-sim`:** any map served as a device over TCP, behaving as the map says (defaults, write-only, action,
  write-1-to-clear, limits, login, persistence): try a host before the hardware exists.
- **`evre` for Python** (`python/`): a device by register name with its map, standard library only:
  `dev = evre.connect_tcp(host, port, 'map.json'); dev['SUPPLY_V']; dev['LED_MODE'] = 'blink'`; a fast stream's
  recording read with `evre.read_recording('run.ADC.evrs')`, a stream live with `dev.stream('ADC')`.
- **Export** for the people and programs that implement or use the device: a Markdown specification (with ASCII
  bit diagrams), a C header, a Python module, CSV; CSV back in. A JSON Schema of the format for other tools. For
  firmware on the EVRe device library, a **device table**: the register images as packed structs, their addresses
  checked at compile time, and the function that serves them (`evre export map.json --to table`); for library 1.1,
  one image on ranges with EVRe Guard's table tied to it (`--to table --lib 1.1`).
- **English and Arabic** (العربية, right to left; the chart, numbers and register names stay left to right), the Help
  pages too; chosen at the bottom of the sidebar.
- **Chart** like an oscilloscope: memory depth apart from the view, Hold / Live, a memory strip, cursors A and B,
  Auto, Manual or Log Y, lanes (a plot per unit, each its own Y range; they scroll and fold when there are many), Normalise, Smooth scrolling that follows the display refresh, the values of every line beside
  the mouse (Hover values). Many fast lines at the display's rate: 64 lines of 1000 Hz at 60 fps on a 4K screen,
  the plot drawn by a graphics card when there is one (Windows, Direct3D 11), on the CPU otherwise. The samples
  kept stay within a RAM budget you set.
- **Measurements** per line: value at A and B, B − A, min, max, mean, RMS, standard deviation, peak to peak and
  the area under the line (W → J and Wh, A → A·s and Ah), and each line's total since Clear (Wh, Ah) summed from
  every sample; columns chosen by a right-click on the header.
- **Recordings:** the chart's view or A → B exported to CSV, pictures of the chart, notes on it; a recording or an
  export opened in a window of its own (its chart, measurements, notes, math lines) while the live chart goes on.
- **Analysis:** a line's histogram or spectrum (Welch, our own FFT) over A → B in a window of its own; a trigger that
  holds the chart on a level crossing, Auto, Normal or Single, as an oscilloscope.
- **Math lines:** formulas over registers (`SUPPLY_V * SUPPLY_I`), drawn and measured like registers.
- **Auto send:** a device that can sends its read-only block by itself at a set rate; each frame is one chart
  point and one CSV row. Its map can say which rates the device really makes (`protocol.auto_send`), and only those
  are offered; under the rate the sidebar says when fewer frames come than were asked for, and why less was asked.
- **Fast streams** (Fast EVRe): a device that samples on its own clock sends numbered blocks; the sidebar starts
  and stops a map's streams, shows the samples a second fitted to the Studio's clock and counts every sample lost.
  Their channels are lines on the chart, from an hour down to single samples 10 µs apart, a spike of one sample
  in millions never hidden, the line broken where samples were lost, measured as any line (between the cursors in a
  frame, whatever the span). A CSV recording records the streams beside it (`run.ADC.evrs`, as they came), and the
  recording window opens them, mapped, larger than the RAM too. `evre record` writes a stream's blocks to a
  `.evrs` file.
- **CSV recording:** one row per poll of the registers you choose (one row per frame with auto send).
- **Monitor:** every frame sent and received, raw reads and writes, to any slave address or as a broadcast.
- **Dump:** each block as the frames carry it: the request and the reply as strips of named fields, the bytes as a hex
  grid with each register a coloured chip, its value beside it; Follow and Hold.
- **Log:** every event in a tab and a daily file; pop-ups for warnings and errors that never block, and that hold
  back a repeat of the same message for 30 s.
- **API:** port 1220 speaks JSON lines by register name (Python, MATLAB, LabVIEW, …); port 1219 is an EVRe
  pass-through for existing EVRe clients. Both share the Studio's one request queue with its polls.
- **Fast:** all device I/O runs on its own thread with a high-resolution poll clock; registers are merged into
  block reads and polls can overlap. About 4000 polls/s against the fast test device on the same computer.

## Quick start

### Build

You need Qt 6.5 or newer with Widgets, Network, SerialPort and Test (Test is required by every build, not only the
GUI test) and the Linguist tools (`lupdate`, `lrelease`: the translations are built into the program), a C++17
compiler and CMake 3.21 or newer.

**Linux** (Debian / Ubuntu):

```sh
sudo apt install build-essential cmake ninja-build qt6-base-dev qt6-serialport-dev qt6-tools-dev qt6-l10n-tools
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

**Windows** (Qt for MinGW 64-bit with the Qt Serial Port module; MinGW, CMake and Ninja from the Qt installer):

```sh
cmake -S . -B C:/b/evre -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=<Qt>/<version>/mingw_64
cmake --build C:/b/evre
windeployqt --release --no-translations C:/b/evre/EVReStudio.exe
```

Keep the build folder in a short path on Windows: long object file paths can exceed the 260-character limit.
The build copies `maps/` next to the executable, at every build.

### Run with the fake device

`tests/fake_device.py` is a small EVRe device in Python (standard library only) that serves the registers of
`maps/example_device.json` on `127.0.0.1:1210`, the Studio's default link:

```sh
python3 tests/fake_device.py
./build/EVReStudio
```

Click **Connect**. The pill turns green, the device ID `0x1001` appears under it, and the Registers tab shows live
values. Tick **Plot** on SUPPLY_V and SUPPLY_I and open the **Chart** tab.

The example map declares a login register, and the fake device accepts the token `example-token` there (another
one with `--token`). Start the Studio with `EVRE_TOKEN=example-token` to log in; any other token is refused, and the
Log says so.

## Command line

```
EVReStudio [--tcp host:port | --serial COMx[:baud]] [--map file.json | --bus bus.json]
           [--plot NAME,NAME] [--tab registers|chart|dump|monitor|map] [--connect] [--fast NAME,NAME]
           [--interval ms] [--inflight n] [--record file.csv]
           [--api] [--api-writes] [--api-writes-danger]
```

For example, connected at start with two lines on the chart:

```sh
EVReStudio --tcp 127.0.0.1:1210 --map maps/example_device.json --plot SUPPLY_V,SUPPLY_I --tab chart --connect
```

A login token comes from the environment variable `EVRE_TOKEN`, never from the command line. `--help` lists every
option.

## Documentation

- **[docs/STUDIO.md](docs/STUDIO.md)** is the full documentation: Part I shows how to use the Studio, Part II is the
  reference (the device map format, the API, the protocol as the Studio uses it), Part III describes the internals
  for people who maintain or extend it, Part IV is about making maps: the Map editor, exporting, overlays.
- **[docs/MAP_FORMAT.md](docs/MAP_FORMAT.md)** is the map format's contract for any tool that reads or writes
  maps, and **[docs/evre-map-1.schema.json](docs/evre-map-1.schema.json)** its JSON Schema.
- **Help (F1)** in the Studio has a short form of Part I.

## Device maps

A map is a JSON file (`evre-map/1`) that lists a device's registers: address, name, type, unit, access (read-only,
read-write, write-only), group, scale and offset, value names, special values, bit fields, limits and defaults,
write behaviour (action, write-1-to-clear), persistence, notes, and `"danger"` for registers that move, power or
reset something. Top-level keys describe the device: its ID, USB IDs, login register, protocol and notes.
`maps/example_device.json` shows every kind of register; chapter 16 of the documentation describes the format and
Part IV how to make one in the Map editor.

## Examples

`examples/` holds API clients that use the example map's registers:

- `examples/python/evre_studio_client.py`: a small client class (standard library only), runnable as a script
- `examples/matlab/evre_studio_demo.m`: reads, writes, streams and plots (R2020b or newer)
- `examples/README.md`: the JSON commands, and step-by-step notes for LabVIEW

## Tests

| Test | What |
|---|---|
| `evre_gui_test` | drives the real window with QtTest against `tests/fake_device.py` (1184 checks with the example map: the login, the Map editor, limits and fields, a bus, broadcast, auto send, fast streams and Listen included; it also starts `evre_fake_fast` for the bus, auto send, fast streams and login required steps) |
| `evre_phone_test` | drives the phone's window (Qt Quick, built with `EVRE_PHONE`) with QtTest: both sizes, tabs, drawer, theme, language, Arabic mirrored, every text inside its parent, the proof P-9; Connect over TCP against `tests/fake_device.py` and over USB through a fake bridge, the device's ID (read again after no answer), reconnecting, a refused token, recording, the Log; the Registers screen: the rows (about twice as many in view as the cards, the values lined up in tabular digits), values, a row's sheet (its trend, Plot, Copy, the quick write by Write or Enter, the number pad), writes read back, the limits asked first, a refused write, the glow, stale values, search, the empty states, no group header over a row while scrolling, the pill's poll rate, the slimmer header; the chart (its bins the desktop's, drawn inside the plot, pinch, drag, double tap, both themes, Arabic, the test feed; the plotted registers' lines, a disconnect keeping them, the legend's values, hide, unplot, Clear, Y auto and manual, fast lines against `evre_fake_fast`, the empty state; the cursors placed where the lines have samples, dragged and their readouts against `statsOf` (*No samples between A and B* for a line with none), the readouts in two rows (the values at A and B, then min, max and mean), scrolling, and their pairs in Arabic; the back at the root keeping a link in the background, a back with the keyboard up, the focus after a row's sheet; a fast line with infinities, the registers' limit leaving room for fast lines, the view's buttons staying chosen; across, the whole window (the plot 75 % of the height or more at 760 x 384, the bars button), the buttons whole at 48 dp; a lost link's gap and the samples' times after a reconnect; the legend over the plot, whole chips and *+N* with the Lines sheet; Measure as the desktop's statistics, live at most four times a second, its columns scrolling under the names; clock times on the time axis, never overlapping; the menus inside the window with an edge); the Monitor (frames, Pause, Clear, the empty state, a fixed-pitch font, the functions' labels by kind, the TX and RX filter, a frame's sheet field by field); the Log's levels (icons, colours, the filter chips, Copy; the chips and Copy and Clear on one row when they fit, else Copy and Clear under them at the end); the Chart's gesture line gone once a finger has used the plot; motion and Remove animations, the buzz; across, the rail (5 register rows and their folding headers at 760 x 384) and the register sheet in two columns; numbers with units one run in Arabic; the Help (the phone's own topic first, none of the desktop-only ones); the dark scrim behind the drawer; the soft keyboard kept off the sheet's field and the drawer's, the drawn icons, 48 dp targets, Arabic's start edge and the muted texts' contrast in the picture; the link's health in the drawer as the desktop's status bar, the pill amber while timeouts rise; every pill and circle a rounded square, a press without a ripple's circle (a long press too), the drawer's names wrapped not cut, a language applied at once, the drawer opening at its top with Connect in sight across, the popups read from the right in Arabic, the legend's chips still while values change, the Registers' groups folding (their rows fading out before their room closes, kept per map, a search finding a folded group's register, no scroll indicator over a folded list that fits; the legend beside the Measure sheet across; a typed polling interval taken without another tap); the last devices and connecting to one at the start, what was open coming back, a lost link and a gateway whose device is off keeping the last values, turning keeping the place, the first frame's colour, one back one step, the pinned tiles, the rows' trends, the Chart's lanes and the Measure strip under it; a map handed over by another app, asked about, kept or refused (210 checks; 1394 with the GUI test's) |
| `evre_map_test` | the map files without a window (37 tests): saved byte for byte, edits, overlays, keys, checks, streams, EVRe Guard's keys and table, and the exports, streams included (the C header compiled with gcc, the Python module imported) |
| `tests/schema_test.py` | the maps against the JSON Schema, a stream's refusals, MAP_FORMAT.md's stream keys (needs the `jsonschema` package) |
| `evre_fast_test` | Fast EVRe without a window (23 tests): the block's rules, a fuzz, the clock's fit against a device 200 ppm fast or slow, the fake devices' source, the chart's store of records and its summaries, a recording written and read back |
| `evre_listen_test` | Listen's capture decoders and its link without a window, a driver or a USB device (81 tests): USBPcap's and usbmon's formats give the same transfers on six made-up scenes (`tests/make_captures.py`), FTDI's status bytes, the device and endpoint filters, a stream cut at any byte, a file replayed, a port finding its device in a made-up sysfs and in made-up Windows answers, configuration descriptors, `UsbPcapCapture` on a stand-in for `USBPcapCMD` |
| `tests/fast_lib_test.py` | the device's helper `lib/fast` compiled with the EVRe library as C++11 to 20 at -O0 to -Os and run, no heap, its stack, its frames through the Studio's parser, PROTOCOL.md's example block (44 checks; needs `g++` and the library) |
| `tests/cli_test.py` | the `evre` command line end to end (62 checks), against its own fake device, a bus of two devices and a fast stream on `evre_fake_fast` (recorded, and checked by `evre check --writes`) and a device whose login is required (which then sends nothing of its own) |
| `tests/sim_test.py` | `evre-sim` driven with `evre`: every behaviour the map describes, a fast stream included (42 checks) |
| `tests/device_table_test.py` | the device table export compiled with the EVRe library and run (24 checks; needs `g++` and the library) |
| `tests/guard_table_test.py` | the EVRe Guard table export compiled with the library and the Guard, and driven at every limit's edges (174 checks; needs `g++` and the library) |
| `python/tests/test_evre.py` | the Python package: frames, maps, overlays, answers matched to their requests, a session against `evre-sim`, a bus on `evre_fake_fast`, fast streams' recordings (one made by hand, one `evre record` writes) and a stream live (`dev.stream`) |
| `tests/api_test.py` | the API end to end, in three modes: `readonly`, `writes`, `danger` (25, 26 and 26 checks); and `fast` (15 checks), which starts its own `evre_fake_fast` and Studio: a fast stream's channels through the JSON port, its blocks through the pass-through, the Python package's client |
| `evre_probe` | the protocol core without the window, for checking a real device; it only reads, apart from the login token when `EVRE_TOKEN` is set |
| `evre_fake_fast` | a fast fake device in C++, for measuring the Studio |
| `tests/fake_login_test.py` | the login of both fake devices, and of `evre_probe`, checked the same way (14 checks) |

```sh
python3 tests/fake_device.py &
./build/evre_gui_test
```

The GUI test and the API test write registers, a danger register included: run them only against the fake device.
Chapter 26 of the documentation describes them in full.

## Licence

Apache License 2.0, as the rest of EVRe: `LICENSE` and `NOTICE` at the top of the EVRe repository. The Studio uses
Qt under the LGPLv3; a binary release ships the Qt libraries as separate files with the LGPLv3 text.

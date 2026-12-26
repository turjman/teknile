# Changelog

## 1.9.1 (2026-12-26)

### Studio and phone app

- **Reconnect by itself** goes on when the link is lost again while the token is on its way, as on a weak Wi-Fi. That was
  taken for a token refused: the app stopped trying and stayed *Not connected*. It stops only when the device itself refuses
  the token. A token that gets no answer is sent again.

### Phone app

- The note on the chart says *Not reached, trying again…* for a device that was never connected. It said *Link lost*.

## 1.9.0 (2026-12-26)

The phone app stands on its own feet: maps open from a chat, recordings are listed, viewed and shared on the phone, and Auto
send and math lines are there as on the desktop. Both apps can remember a device's login token.

### Studio and phone app

- A device's login token can be remembered: tick **Remember on this PC** (Windows) or **Remember** (the phone) beside it. It is
  kept for that address once the device has taken it, encrypted by Windows or by Android, and forgotten when the tick is taken
  off or the device refuses it. The phone app then connects by itself when it opens; it asked for the token every time.

### Phone app

- A map sent to the phone opens from where it is: tap the `.json` file in a chat, a mail or the files app and choose
  **EVRe Studio**, or share it to the app. It names the device and its registers' count and asks first; **Use this map** keeps a
  copy in the app and lists it with the other maps. A file that is no map says why.
- Registers: the small lines have colours by their units (volts one, amperes another, temperatures a third) and are no longer
  all grey. The bar at a row's start alone says that the register is on the chart, in its line's colour there.
- **Recordings** in Settings lists every recording on the phone with when, how long and how big: **Share** sends one to a mail, a
  chat or a drive, the bin deletes it once asked, and a tap opens it in a chart of its own, with cursors and Measure. When a recording ends, Share is right there. Until now a cable and a PC were needed.
- **Auto send** on the phone, in Settings: a device that offers it sends its values by itself, at a rate you choose. Off at every
  start, since it writes the device's CONFIG; Disconnect switches it off in the device.
- **Math lines** on the phone: a line from a formula over registers, `SUPPLY_V * SUPPLY_I` for a power, with the names and signs to
  tap. Until now they were the desktop's alone.
- The chart stands on its last values as soon as the link falls silent, and a note says since when. A short window slid past them
  and was empty, without a word.
- Connect: the hint in the token's field is there only while the field is empty. With the keyboard up it was drawn over the
  token typed.
- While the app starts its icon is on the screen, not an empty one.

## 1.8.0 (2026-12-25)

The phone app needs fewer taps: lines are chosen on the Chart, the last device is one tap away, and writes are allowed in
the register's own sheet. The library's tools, the Studio and the phone app were read through for faults: 53 are fixed,
some of which lost data or wrote a wrong value.

### Studio

- Closing the window with map edits: when **Save** is answered and the map is not saved after all (the file dialog
  cancelled, the file not writable), the window stays open. It closed and the edits were lost.
- A fast stream's channel given another type, scale, offset or unit in the map is drawn as defined now. The chart kept
  reading it as before until the next start; the stream's lines now leave the chart and are ticked again.
- A Y range as narrow as the rounding of its numbers (Ctrl + wheel kept turning, a math line that comes out a hair
  apart) no longer hangs the window.
- The chart's **Clear**, or a line taken off, also takes the samples that waited while the lines were measured. They came
  back on the cleared chart, and a recording's columns could stand on it twice.
- The Log shows an event again that comes again after **Clear**; the tab stayed empty while the same fault went on.
- The Window and Memory boxes write 10000 s and more whole (*10810 s*, not *1.081e+04 s*).
- The trigger's level keeps all its digits when Enter is pressed in its box with nothing typed.
- The Fast streams card follows a channel renamed or described anew in the map.
- **Value…** of a bit field 32 bits wide offers and takes its whole range. A value over 2147483647 was offered as 0, and
  OK wrote that.
- A recording's notes file that cannot be read is kept (`….notes.json.unread`) when a note is added, and the Log says so.
  The new notes were written over it.
- Saving a map on a full disk no longer empties the map file, and no longer says it was saved: the new map takes the
  file's place only once it is written whole.
- Map editor: a register whose `default` is written as a value's name, that name changed: the map saved did not load
  again (*"default" names no value of it*). The default is saved as its number then.
- A signed register shown in hex takes the hex it shows: `0xFFFE` for -2 in an `i16` was *out of range*.
- A recording whose file name has a bracket in it (`run [1].csv`) opens with its fast streams; `run.csv` no longer opens
  with those of `run.2.csv` too.
- A recording keeps its columns: with another map loaded, or a scale changed, while it runs, a register's new value no
  longer lands under the old name or in another scale.
- Recordings and CSV exports keep every digit of a whole number: a `u32` past 999 999 999 was rounded to nine
  (4000000001 was written *4e+09*).
- A recording on a full disk ends and says so. It went on counting rows that were nowhere, and said they were saved.
- A fast stream's recording keeps what it holds when another map is loaded and the first one again: its file began anew,
  and the blocks before were lost.
- A fast stream stays switched on across a lost link also when the link is lost while the stream is being switched on:
  it was given up as if the device had refused it.
- API: `get`, `stream` and `set` of registers with a gap between them that the device refuses to read over work, each
  register read alone then, as the polls do. They failed with *offset out of range*.
- API: `set` of a write-only register answers `ok`; it said *written, but the read-back failed*.
- API: `write` takes `"hex":"0x02"` as the one byte 02. It wrote two, 00 and 02, the second into the next register.
- A recording cut off in the middle of its last row (a crash, a full disk) opens with every column: a lone `-` at its
  end left the whole column out.
- A notes file with a note whose `time_s` is no number is said to be unreadable, not read without that note.
- Spectrum: a line's mean stays at 0 Hz. 12 V with 2 V of ripple at 50 Hz read a peak of 12 V at 0.49 Hz.
- Histogram: values very close together with one far away (a spike) no longer fall into a single bin.
- An answer whose count was broken on the line (a serial link with noise) costs that one request. The Studio waited for
  up to 64 KB, and every request timed out until they had come.
- Bit view: a click on a flag that a written 1 clears (`w1c`) clears that flag alone. The other flags set were written
  back as 1, which cleared them, and the one clicked stayed; a change of another field in the register did it too.
- Quick write: a name picked from the list writes its own raw number also when that is negative on a register with a
  scale (-1 went out as -10), or when the names are numbers themselves.

### Phone app

- **Lines** on the Chart lists the registers that can be drawn, with a search and their values now: a tap puts a line on the
  chart or takes it off, without leaving it. The empty Chart opens the same list. Each line took five taps over two screens.
- Not connected, the strip under the registers names the last device: **Connect** takes it up again at one tap, **Other…**
  opens the Connect page. One that wants its token opens the page at the token, a USB board that is not plugged in at its
  row.
- With writes off, a register's sheet has **Allow writes** itself, the same switch as in Settings: the value's field is there
  after one tap, with the sheet still open. It sent you to Settings, and the register had to be found again. Writes are still
  off at every start.
- The protocol's own registers (DEVICE_ID, STATUS and so on) start folded, so the device's come first; a tap on **Protocol**
  opens them, and that is remembered. Groups folded before stay as they were left.
- **Theme** in Settings is **System**, **Light** or **Dark**. System, a new install's, follows the phone's day and night
  while the app runs; a look chosen before is kept.
- The **Monitor** no longer turns the screen by itself: it shows the way the phone is held, and has the Chart's turn button.
  A long frame shows its first three lines of bytes and its size; a tap on it shows them all.
- The menus have a new look: an icon on every row, a thin line between two, and what a row is set to at its end. A line's
  menu says which line it is and lights it; the time shown is three squares; the map, the baud rate, the language and
  the fast lines come as a sheet from the foot of the screen, with the choice ticked. Several fast lines can be ticked
  without opening the list again. A map's **Open a file…** is the last row of its list.
- In Arabic, a message that begins with a register's name (*FAN_SPEED: ...* in the Log) reads in the right order.
- **Enter** pressed twice on a register's new value writes it once: the second waited for nothing and was sent too.
- Another map chosen while a recording runs ends the recording: the file went on with the new map's registers under the
  names of the old.
- A file with no registers chosen as the map (a bus file) is refused with the reason, and the map stays. It emptied the
  app, at the next start too.
- With two boards of the same kind on the phone, the one connected to unplugged: the app no longer goes on with the other
  by itself.
- A USB board that refused for want of a login is opened again from **Recent**. Its row asked for a token, which then went
  to the host typed under **New address**.
- A link that came up while the app was in the background is kept with the screen off too, once the app has been in front:
  Android refuses its service in the background, and it was not asked for again.
- On a phone 320 dp wide the button of a pinned register is its pin alone; it read *Un…*. *Take off the chart* is no
  longer cut there either.
- Two recordings started in the same second have a file each.
- A recording on a full disk ends and says why; it said *Saved* with rows the file did not hold.
- A number typed with the Arabic decimal point (*٢٫٥*) is taken, and the Chart's Y range takes Arabic digits as a
  register's value does.
- A Connect refused at once with **Reconnect by itself** off could close the app: Android ends an app whose service is
  stopped before it has come up.
- A value chosen from a register's list is written as its own raw number when the register has a scale or an offset: raw 3
  at a scale of 0.1 went out as 30. The value now is ticked in that list too.

### Protocol and device library

- `lib/ports/stm32h7/malloc_lock.c`: the heap lock may be taken again while it is held, as newlib does (`realloc` calls
  `malloc`). Before, the interrupts it masks stayed masked after such a call.

### Maps and tools

- A value name written on a register with a scale or an offset sends the raw number the map gives it (a name of 3 on a
  scale of 0.1 went out as 30), and a name that is itself a number ("1", "2", "4") no longer ends the program.
- A CSV sheet with a brace in a field's name is read back. A field's name with a `%` and a digit in it stays whole in
  the Python module. A map that needs more than 255 ranges is refused by the device table for library 1.1 (256 was
  written as 0, and the device then refused its whole bank).
- `evre`: `--slave` takes 1 to 255 (257 went to slave 1); a register named twice in `read` is shown twice, not four
  times.
- `evre-sim`: DEVICE_ID and STATUS refuse a write also when the map does not list them, an answer sent to it is not
  answered, and a moving value with a `min` or a `max` alone stays inside it. A login token written to it, taken or
  refused, can no longer be read back.
- Python package: a count broken on the line costs one answer, not every answer after it; a refused token closes the
  link; a `Studio.stream` with a period longer than the timeout waits for its lines.

## 1.7.0 (2026-12-23)

The device library 1.1 with EVRe Guard (an optional login and register checks), the phone app's new design, and every
window looked at with long names and little room. `docs/PROTOCOL.md` describes library 1.1, its "Migrating from 1.0"
says what a device or a host must know, and `REVIEW.md` holds the review and its decisions.

### Protocol and device library

- Library 1.1 (`EVRE_LIB_VERSION` `0x0101`): every 1.0 name with its value but the struct tag (`struct evre_base`
  now; `base_t` and `protocol_base` still name it), and every 1.0 member of `evre_base_t` at its 1.0 offset.
  Rebuild everything that includes `EVRe.h`.
- Ranges of readable and writable bytes in place of the pointer table (`D_RANGES`), checked by `protocolInit()`;
  the reserved bank served in place (`A000` is `nullptr`).
- A read handler and a write handler, asked before a request is answered or stored, with the frame's slave.
- A host's mirror sets `ACCEPT_READ_RESP = 1`; a device that takes broadcasts into its bank sets
  `ACCEPT_BROADCAST_D000 = 1`, and says so in `STATUS` bit 14.
- Frames answered differently on purpose: a `READ_RESP` or `WRITE_ACK_RESP` sent to a device (code 2, silent), a
  write to an unknown bank (code 3), a broadcast into the device bank of a device that takes none (code 3, silent),
  a wrong start or end byte (code 1), an unknown function code (2), the queue zeroed past `MSG_CNT`, a `WRITE_ACK`
  decoded in place, a request past `0xDFFF` (5).
- A new code, 13 `LOGIN_REQUIRED`, which the library reserves and never returns itself.

### EVRe Guard, part 1: the login

- `lib/guard/evre_guard.*`, beside the library and optional: a token written to a login register opens a session;
  without one every request is refused with 13; a lockout after wrong tokens, and a logout after an idle time.

### EVRe Guard, part 2: the register checks

- `lib/guard/evre_guard_desc.*`: a const table made from the map says, for each register a host may write, its
  place, size, type, raw limits and the values that always pass. The check walks every register a frame touches,
  after the login and before the library stores a byte: a value outside the limits, NaN or an infinity is refused
  with the new code 15 `VALUE_REFUSED`; a byte no entry covers, or part of a number, with 3. Nothing is clamped,
  nothing stored. A bad table refuses every write to the device bank and lets the reserved bank through.
- `lib/EVRe.h` reserves 15 `VALUE_REFUSED`; the library never returns it.
- Two additions to the table: the flag `EVRE_GUARD_CLOSED` (only the listed values pass, whatever the limits say)
  and `zero_bits` (bits that must be 0); either refused with 15. The table's checks refuse an unknown flag, a closed
  register with no listed value, and `zero_bits` past the register's width or on an `f32`.
- A device sends its own frames only while `evre_guard_logged_in()` reports a session (PROTOCOL.md, the wiring
  example).

### The map format

- A new optional register key, `past_limits`: `"refuse"` (the default) or `"clamp"`, what the device does with a
  value past `min` or `max` (MAP_FORMAT.md 6.1, the schema, the Studio's model, editor, CSV and exports).
- Two more: `closed` (only the value names, the specials and an action's idle value may be written) and
  `reserved_zero` (the bits no field covers are written 0), in the same places.

### The tools

- `evre export MAP --to guard` and the Map editor's **Export > EVRe Guard table**: EVRe Guard's table (`.h` with the
  typed raw limits, `.cpp` with the value list and the entries). `--check` compares with the files there and exits
  1 when one is older than the map; it works for every export with `-o`.
- The map check names what the Guard's table takes in place of the map's numbers (a limit past the type or between
  raw steps), its export errors, `clamp` without limits, and a gap between two registers a host writes.
- EVRe Studio, `evre`, the API and the Python package send a value past the limits of a register that clamps without
  asking, never send NaN or an infinity, refuse a broadcast of part of a number, and name code 15 *value refused*.
- `evre-sim --strict` answers as a device with the Guard: 15 for a value, 3 for part of a number, and clamps a
  register that clamps; `closed` and `reserved_zero` are refused with 15.
- The hosts ask before (the window) or refuse (the API, `evre`, the Python package) a value outside a closed set or
  with a reserved bit set; the Guard table writes `EVRE_GUARD_CLOSED` and `zero_bits` from the two keys.
- `evre export MAP --to table --lib 1.1` and the Map editor's **Export > Device table for library 1.1, with EVRe
  Guard**: one image of the device bank served through ranges (one per run of read-only or writable registers, so
  their order is free) and EVRe Guard's table from the same registers, each entry tied to its member of the image
  by a `static_assert`. `--to table` alone writes the table for 1.0 as before, byte for byte.
- The C header and the device table write an `f32` limit past the largest float as the largest (it was `inf`).
- EVRe Studio, `evre` and the Python package name code 13 *login required*. A register refused with 13 is asked again
  at the next poll (only 3, 4 and 5 mark it *not available*), and the Studio does not log in again by itself: the Log
  says so once for the device. The phone app does the same.
- One value to several registers (the desktop's dialog) and the phone's write sheet ask by the same rules as a single
  write on the desktop: closed sets and reserved bits too, and not for a register that clamps.
- `evre_fake_fast --login-required` plays a device whose login is required.
- CI runs the library's suite (`tests/run_lib_tests.py`) on Linux and Windows.

### EVRe Studio

- **A silent device's last value was recorded and plotted as if it were new.** With the link open and the device not
  answering (a gateway whose board is switched off), every poll that timed out repeated the last value on the chart and
  in the CSV recording, on the desktop and the phone. The cells are empty now, and the chart gets no point, until the
  device answers again. Recordings made before may hold such repeated values.
- **Every window looked at with long names, extreme values and little room**, in both languages and looks, on Windows and
  Linux. What was found and is gone:
  - A register of more than 24 bytes was edited and copied as the column shows it, cut: a write of it was refused with
    *32 hex bytes needed, got 24*. The box, the copy and several registers' common value hold all of the bytes.
  - A number past 1e9 or too small for four decimals has an exponent (`-1.234568e+30`): cut by its column it read as
    another number.
  - The mouse wheel over a list or a number box in the Map editor's form or in the sidebar scrolls it and no longer
    changes the value under the pointer.
  - One register of bytes made the Value column so wide that every value was out of a small window; a long name left the
    quick write's box a few letters wide; beside a bus's device picker the search had room for *Search…* alone. Each
    keeps its room now.
  - With a fast stream in the map the window could not be narrower than 1364 px: *Older samples* goes under the Chart's
    first row with the memory's note. A long stream's and channels' names are cut in their middle, not through a letter.
  - A list opened from a box is as wide as its longest entry; a text too long for a box ends in "…", in Arabic at its
    end too; the Map editor's checks wrap in their list; small windows of a formula, a bulk write and an analysis no
    longer lay their texts over each other; a question in Arabic reads in the right order.

### The phone app

- **It opens where it was left, and connects by itself.** The last device is connected to when the app opens (a switch
  in Settings, on by default; not after a Disconnect), a USB device that is not plugged in is waited for, and one that
  wants its token opens Connect on it. The screen, the chart's lines in their colours and its time window come back;
  Allow writes always starts off, a token is never kept, and a fast stream is not switched on by a start: the Chart
  offers **Turn on**.
- **A lost link leaves the last values in place**, greyed, until it is back: no row moves, an open sheet keeps what is
  typed, the chart stands still, and its lines and the trends break where nothing came. The header says *Reconnecting…*,
  or *No answer* while the link is open and the device silent; a link counts as connected only once the device has
  answered, so a gateway whose device is off no longer shows green.
- **One header**: the screen's name with the link's line under it (a tap opens Connect), **Record** with the time so
  far, and **Settings**. The old drawer is two pages now, Connect and Settings.
- **Connect**: the USB devices plugged in now, the last five devices that answered (a tap connects, with the map they
  had), and a new address. The page closes by itself once the link it was asked for is up.
- **The Registers**: rows about half as high, each with its value and unit at one edge and a small live trend, in the
  line's colour while it is on the chart; an enum by its name. **Hold a register to pin it** as a tile over the list,
  eight at most, kept for the map.
- **The Chart in lanes**, one plot per unit, with one bar of icons, upright as well as across; a button turns it
  across. **Measure** lies under the plot in place of a sheet over it.
- **A language chosen in Settings applies at once**: the link, the list's place and the page stay. *Restart now* is gone.
- **Android's back does one step at a time**: an open list of choices, a question or a menu first, then its page; then
  it clears a search.
- **Long names and small phones**: a register's sheet says its whole name, long choices take two lines, all the bytes of
  a register are edited and copied; names are cut in their middle (they differ at their ends) and a number keeps its
  exponent. On a small phone no button lies over another (the Chart's bar, the side rail, the Monitor's *Clear*), the Y
  range's buttons stay in view, the Lines sheet writes the value under the name, and Help's examples wrap instead of
  sliding the page sideways, in a fixed-pitch font of the phone's; a back from Help returns to Settings.
- **The start is in the app's own colours**, dark or light, with no black or white picture before the first frame, and
  turning the phone keeps the list's place, the chart's lane and what is typed.

## 1.6.0 (2026-11-22)

The phone app: EVRe Studio on Android, with the Registers, the Chart, the Monitor and the Log.

### EVRe Studio

- **The phone gets an interface of its own** (Android, the skeleton): a window in Qt Quick, drawn by the phone's
  graphics card, with a header (the menu, the screen's name, the link's state), the Connect drawer (the dark theme and
  the language at its bottom), a tab bar for Registers, Chart, Monitor and Log, and right to left in Arabic. The
  screens say what will come; the desktop's widget window is no longer built for Android, and the desktop does not
  change. A proof screen (`am start ... --ez p9 true`) measures a live list's frames.
- **Connect and the Log on the phone.** The drawer connects to a board on the phone's USB port (Android asks for the
  permission, and the drawer says it waits for it) or to a device over TCP (host, port, token), with a map of the
  app's or one picked from the phone. Under Connect: what the link is or why it went down, and the device's ID.
  Reconnect by itself, polling and its interval, Allow writes, and Record, a CSV into the app's own folder
  (`Android/data/com.teknile.evrestudio/files/recordings`). A refused token or a refused USB permission stops the
  tries. The header's pill shows the link's state in its colour and opens the drawer; the Log screen lists what
  happened, Copy and Clear.
- **The Registers screen on the phone.** Every register of the map as a card in sections by group: the name, the
  value large with its unit, the decoded text, the address; a search field; the desktop's glow on a change, a greyed
  *not refreshed* value and a refused register in red. **Write** (or a tap on the card) opens a sheet from the
  screen's foot: the value or an enum's list, Apply, the map's limits asked first, the answer (written and read back,
  or the refusal's text); with no link or Allow writes off it says so. The "⋯" button: Plot, Write…, Copy. Started
  with `--ez perf true`, the app writes its frame rate to logcat (`EVRE_PERF`) while the screen shows.
- **The phone's menu button showed an empty box** on a Samsung phone: its font has no "☰". The three bars are drawn
  now, and no screen uses a symbol character.
- **The phone reads the device's ID again** when the first read after a connect gets no answer (a board still
  booting when the link comes back, or a simulator restarted): three more tries a second apart, *reading the device
  ID…* meanwhile. Before, the drawer kept *DEVICE_ID not read* until a manual reconnect.
- **The phone's screen darkens behind the drawer** and the write sheet in the dark theme too: Material's grey wash
  made it lighter instead.
- **The keyboard covered the write sheet's field on the phone** while typing (a Samsung phone): Android now makes the
  window smaller over the keyboard, and the sheet and the Connect drawer keep the field typed in (the sheet's Apply
  too) above it where Android does not.
- **The phone with the screen off, its Help, each screen's orientation and the back gesture.** While a link is
  wanted, Android's foreground service keeps the app going with the screen off, its notification saying the link's
  state and the recording's time; the screen stays on while connected (a switch in the drawer). The drawer's Help
  shows the desktop's Help, every topic, in English and Arabic. The Chart and the Monitor turn the phone to
  landscape; the Registers and the Log follow the way it is held. Android's back closes the Help's page, the Help, the write sheet,
  then the drawer; with nothing open the app goes to the background. A release now also ships
  `EVReStudio-<version>-arm64.apk`.
- **The phone's Help fits the phone.** It starts with a topic of its own, *Using the phone app* (connecting, the
  Registers and the write sheet, the Chart with its gestures and cursors, the Monitor and the Log, recording with the
  screen off, the back gesture), in English and Arabic; then the desktop's topics that apply, without the Map editor,
  the API, the Dump, the command line and Keys & mouse, which the phone has none of. The desktop's Help is unchanged.
- **The phone's Reconnect by itself never found a USB board again** after the board reset or was plugged in again:
  Android gives it another name, and every try looked for the old one. It is found by its USB IDs now.
- **The phone's device line stayed at *reading the device ID…*** after a Disconnect, and the cancelled read was logged
  as an error: the line says *Device ID not read yet*, and the Log stays quiet.
- **The phone's write sheet refused *1,5* and Arabic digits** (a comma keypad, an Arabic keyboard): both are numbers
  now; hex and binary stay as typed.
- **The phone's drawer wrote the chosen USB / TCP in black** on the accent's blue in the light theme; it is white in
  both themes now.
- **Two runs of the phone test at once no longer touch each other**: each keeps its settings and recordings in a folder
  of its own (one run's theme switch had turned the other's pictures light).
- **The phone's screens polished by eye**, in both themes and languages: drawn icons on the tabs, the chosen tab on a
  pill; a search field with a magnifier and a clear cross, the count at the list's foot; group headers that stay at
  the top; cards with the address beside the name, the value as the hero, a ripple on a press, chips for *not
  refreshed* and *on the chart*, a red edge for an error; a card that says how to connect, with a button to the
  drawer; the drawer in sections (Link, Device, Polling, Recording, Display) with Connect as the primary button and
  the link's state by a coloured dot; the write sheet with a drag handle, an enum's values as a list, the warning in
  its colours and the answer on its tone; the Log's time over each line, a bar for warnings and errors, an empty
  state. Every button 48 dp; the cards keep a phone's width in landscape.
- **The chart on the phone, its core.** The Chart screen draws its lines on the phone's graphics card, binned
  exactly as the desktop's chart bins them: a grid with the time and value labels, Live and Hold, the window (10 s,
  1 min, 5 min); a pinch zooms the time, a drag looks back and holds, a double tap goes live again. Time runs left
  to right in Arabic too. The registers come onto it with the next part; a test feed (`am start ... --ez chartdemo
  true`) draws 8 lines at 1,000 samples a second and measures the frames. The desktop's chart does not change: its
  data and binning moved into a file that both charts share.
- **The phone's chart shows the registers.** A register plotted from its card's "⋯" menu is a line in the theme's
  next colour, fed with every poll's samples; a disconnect keeps the lines and what they hold, as on the desktop. A
  legend over the plot has a chip per line (its colour, name and latest value with its unit, sideways when they do
  not fit): a tap hides or shows the line, its "⋯" button offers Hide and Take off the chart. **Y auto** (on) spans
  the values in view; off, a small sheet takes Min and Max. **Clear** empties the lines. With a map that has fast
  streams, **Fast lines** lists their channels: one chosen switches its stream on and draws it as the desktop draws
  a fast line. With no line, the chart says how to plot one, with a button to the Registers screen.
- **Cursors and the Monitor on the phone.** **Cursors** on the Chart screen puts A and B on the view and holds it;
  each is dragged by its round handle. Beside the plot (under it in portrait) the readouts give A's and B's times and
  B - A, and per line its values at A and B, B - A, and min, max and mean over A..B, as the desktop measures them.
  The Monitor screen shows the frames on the link, each its time and direction over its bytes in a monospaced font
  (left to right in Arabic too); **Pause** holds them, **Clear** empties the list.
- **The phone's cursors, after the review of their pictures.** **Cursors** puts A and B where the lines have samples
  in view (a quarter and three quarters of that span), so a view whose data starts late no longer reads a dash for
  every A, B - A, min, max and mean. The readouts scroll when they do not fit, with a scroll bar that stays shown and
  a fade over the edge that has more, instead of a row cut through its letters at the panel's foot in landscape. A
  missing value is an em dash, and each label stays with its value: in Arabic A, B and B - A read *B 5.11 V*, never
  *- B - A*. Android's back also closes the drawer or the Help while it is still sliding in (it went to Android, and
  the app went to the background with the drawer half open).
- **The phone's back with nothing open no longer ends a link.** On Android 16 it finished the activity, and the
  process with it: the link, the service and a recording were cut. While a link is wanted or a recording runs, the
  back now moves the app to the background as Home does; with no link it closes the app as before. A back while the
  soft keyboard is up only hides it (from the search field it quit the app), and a card's "⋯" menu no longer gives
  the focus back to the search field, whose keyboard came up again after a Plot.
- **The phone's Monitor in a fixed-pitch font.** On a Samsung phone the bytes were drawn in Roboto ("monospace" is
  not a family Qt finds on Android), the "1"s narrow and the rows' bytes out of line; now Droid Sans Mono or the
  platform's fixed font.
- **The phone's chart keeps its plot in landscape.** On a Samsung phone across (384 dp high) the plot had about a
  quarter of the height under the header, the buttons, the gesture line and the legend. Across, the header and the
  tab bar are lower (48 dp), the buttons as narrow as their text (still 48 dp to the touch), the gesture line goes
  (upright and in Help it stays), and the legend shares the buttons' row when about a chip fits after them: the plot
  keeps half the height or more. A legend with more chips than room shows that it scrolls: a fade at its end, and at
  its start once scrolled (the last chip was cut at the screen's edge). The menus (a card's "⋯", a chip's, Fast
  lines) stay 8 dp inside the window, grow from their button toward the screen's middle (mirrored in Arabic), and
  have an edge in both themes: a card's menu touched the screen's right edge, its dark face lost on the dark page.
- **The phone's Registers and Log no longer turn the phone upright.** They asked Android for portrait, so a tap on
  Registers while holding the phone across for the Chart flipped it; they follow the way the phone is held now. The
  Chart and the Monitor still turn it to landscape.
- **Fine detail** in the Display menu (on by default, saved): on a scaled screen a line is binned per device pixel,
  not per logical pixel. At 225 % a noisy line over a 1 min view was drawn as steps 2.25 pixels wide and looked
  smoothed out on the screen, and *Copy picture* showed it as separate bars with faint joins; now both show every
  swing as one line. It costs more drawing time: turn it off when a busy chart runs slow. Nothing changes at 100 %.
- **No dashes in a copied picture.** A line with bars in about half its pixel columns (a slow sine at two or three
  samples a column) was drawn by the CPU as wide bars joined by hairlines: dashes in *Copy picture* and *Save
  picture*, where the screen showed one line. The thin joins are kept for lines of bars in nearly every column.
- **The Window and Memory boxes no longer put an old length back.** A box only clicked in, or left when a menu took
  the focus, applied its text again: a window changed since (a span shown, a recording zoomed) jumped back to the
  box's length, clipped to the memory. Now a box applies a length only when one is typed or picked.
- **A refused token stops the reconnecting.** A device that refused the token and closed the link was tried again
  twice a second for as long as *Reconnect by itself* was ticked, the pill showing only that it was connecting.
  Now the link stays closed and the pill says *token refused: type the right token, then Connect* (the reason in
  the Log). With no token, a device that refuses the device ID read while its map declares a login register is said
  to want a token (the Log, and the pill when it closes the link), and is not tried again by itself either.
- **Touch scrolling.** On a touch screen (a Windows one, and the phone) a finger dragged over any list, table or
  panel scrolls it, with momentum, wherever it comes down, and presses or selects nothing; a tap is a click. A drag
  that starts on a selected row selects the rows it passes; a fast flick glides on, and at an end of a list its frame
  lights. On the phone the lists no longer tear or keep old strips while they scroll (Qt's own touch scroller did,
  QTBUG-135011). Before, only the scroll bars moved them, and a finger's
  drag over a list selected its rows. The mouse is unchanged.
- **The phone app, designed by eye after a week on a real phone.** The Registers are rows like the desktop's table
  (about twice as many in view), in groups that fold (kept per map); a tap opens the register's sheet: its value, a
  trend of the last seconds, Plot and Copy, and the quick write by **Write** or Enter, read back. The pill shows the
  poll rate and opens the Connect drawer, where the link's health reads as the desktop's status bar (the pill turns
  amber while timeouts rise). Across, a rail of the screens on every screen and the Chart on the whole window, with
  the legend over the plot (whole chips, *+N* for the rest, a Lines sheet) and a **Measure** sheet with the
  desktop's statistics over the view or A to B; clock times on the time axis. A polled line breaks where the link
  was lost and keeps the samples' real times after a reconnect. The Log's levels have icons, colours and filter
  chips; the Monitor colours each frame by kind, filters TX or RX, and a tap decodes a frame field by field. The
  screens move as they change (none when Android's *Remove animations* is on), and the phone buzzes briefly when a
  link comes up and when the device takes a write. Every chip, button and tag is a rounded square; a language
  change offers **Restart now**; the app has an adaptive launcher icon.
- **The phone's cursor readouts read in two rows**: the values at A and B with B - A, then min, max and mean, so
  *mean* is never left alone on a line (the Arabic labels are shorter on the phone, so both rows fit there too).
- **The phone's Log keeps its filters together**: the level chips on one row, Copy and Clear beside them when they
  fit, else on the next row at its end. The Chart's gesture line (pinch, drag, double tap) goes for good once a
  finger has used the plot, and its row goes to the plot.
- **A typed polling interval is taken once the typing rests** on the phone (*10* over *100* needed another tap); a
  line with no sample between the cursors says *No samples between A and B*; an enum's chosen value has a tick, not
  a round radio; the legend stays beside the Measure sheet across.

## 1.5.0 (2026-11-07)

Room to focus: the sidebar and the quick-write panel fold away.

### EVRe Studio

- **The sidebar folds.** The chevron at the end of the *EVRe Studio* title row, or Ctrl+B, folds the sidebar to a thin
  bar: the connection dot (its tooltip gives the state and the poll rate), one icon per card, Help and Language. An
  icon opens the sidebar at its card. The sidebar slides (not when Windows' animation effects are off), the fold is
  remembered, and folding never disconnects or stops the polls, a recording or the API server. Mirrored in Arabic.
- **The quick-write panel folds.** A chevron on its title folds the Registers tab's quick-write panel to that one line,
  remembered; the table gets the height back and keeps the selected row in view.
- **JSON errors in our own words.** A bus file or a recording's notes file that is not valid JSON names the place and
  the reason as the map's errors do (*line 3, column 19: unexpected character ']'*), in English and Arabic; the API
  server says *not a JSON object* for a request that is valid JSON but not an object.
- **Arabic.** Latin pieces stay whole in the chart's memory list, the lane list beside Y range, the recent
  recordings, the bulk write's notes and the Dump's fast and bus lines.

### Releases

- `evre.exe`, `evre-sim.exe` and the Windows installer carry a version block (product, version, description), as
  `EVReStudio.exe` already did: code signing needs it.

## 1.4.1 (2026-11-05)

Fixes found while the website's tutorials were written: the Studio now does what its guide says, and the guide says
what the Studio does.

### Changed: the Python export's DEVICE_ID

- **A map exported as a Python module** (Map editor, Export, or `evre export --to py`): `DEVICE_ID` is now the map's
  device ID, and the protocol's register of that name is `REG_DEVICE_ID = 0xa000` (a register named as one of the
  module's own names gets `REG_` before it, with a comment). Before, the register's address 0xA000 overwrote the device
  ID. **A script that used `DEVICE_ID` from an old export as the register's address must use `REG_DEVICE_ID`.**
- `evre export` refuses a map that `evre validate` refuses (a min above its max, a name used twice): it lists the
  errors, writes no file and ends with exit code 1. Warnings do not stop it.

### EVRe Studio

- **Registers tab.** A changed value glows again; a selected row keeps its colours, a stale value's grey too; the
  Decoded column is as wide as its text and a width dragged wider stays; F2 on any cell of a row edits its value; not
  connected, no editor opens; a value name picked from the list is written and logged as its number (`= 2`); the list
  follows the device after a pick; a bit in no field says so; a bulk write's refusal is named in the status bar.
  *1 register*, *1 device* and their plurals; the saved path no longer breaks after *C:*; tooltips for Record CSV,
  Clear cursors, Mean, RMS and Latency.
- **Glow.** Changed values glow only after a rest, with an arrow for the direction; Registers → Glow turns it off.
- **The selected row stays in view.** Selecting a read-write register near the bottom of a long map no longer hides
  it under the quick-write panel; every list and table keeps its current row in view when it gets shorter.
- **Map editor.** New and Open ask first when the map has changes not saved; Ctrl+Y and Ctrl+Shift+Z redo on Windows;
  a key typed into a group cell starts the group anew; the value names' Hex box and the Bit fields page follow at once;
  saving after changing one fast stream writes the others as they were; the Markdown export's table headers are in the
  export's language; a map that extends itself names its base once.
- **Chart.** The Y boxes show what was made of the typing (a min above the max swapped, 12 and 12 as 12 and 13, a
  refused Log min); the info line keeps its count at the narrowest window; a drag with nothing to pan to says why; the
  Drawing list names each graphics card once; a change to one math line keeps the others' samples; the measurements'
  time over a held view follows the clock; the totals since Clear bridge two poll intervals when the polls are slower
  than one a second; the trigger's level box holds six digits; the crosshair box shows whole numbers without decimals;
  *1 bin*, *1 sample*, *takes 1 value*. The math dialog's Tab takes a suggested name, as Enter does, and its help lists
  `bits(x, lsb, width)`.
- **Fast streams.** After Start the card says *waiting for the first block* until one comes; the rate's tooltip says
  ppm once; the `.evrs` line in the Log gives its path in the system's separators.
- **Dump, Log, recording window.** A byte's tooltip follows the byte under it; a fast channel's tooltip breaks at its
  parts, never mid-phrase; Show info off hides the info lines already in the Log, on brings them back; the Lines list
  stays open with 13 lines or more; a math line naming a column the recording lacks says so; a CSV of titles only reads
  *no samples*.
- **Start.** `--map` no longer empties the map chosen last in the settings; a map that does not load says so over the
  window, once it is shown. `EVReStudio --help` and `--version` go to the console they were started from, or to a
  window in a fixed-pitch font when there is none; a bad option ends with exit code 1.
- **Arabic.** Every new text translated; *offline* (a device that does not answer) has its own word, apart from *not
  connected*; one name for Copy decoded; *10 kS/s مضبوط*; the Log opens at its lines' start, left to right; the pop-up's
  count is whole; the write line in the Log, raw bytes, a lane's manual range and the recent recordings keep their
  numbers and paths in order.
- **Downloads.** The map format's JSON Schema ships beside the README in the zip, the installer and the Linux tools'
  archive, and its `$id` is where it can be fetched.
- **The guide** (STUDIO.md and the Help) corrected where the tutorials found it wrong: Slave applies at once, an offline
  device's values, *(no group)*, a held view's frame rate, the legend's number format, the Monitor's notes for auto send
  and fast blocks, the Dump's menu, `evre-sim`'s STATUS, `evre record`'s ppm and more.

## 1.4.0 (2026-11-02)

### EVRe Studio

- **Listen: hear what another program says to a USB device.** A third choice in the Connection card, beside TCP and
  Serial / USB, for a port another program holds: the Studio reads the USB traffic under it with the system's own
  capture and **sends nothing**. USB CDC boards and USB-UART bridges, on Windows and on Linux. Windows: USBPcap, a
  capture driver installed once, which the Studio starts for that one device; it lets only an administrator capture, so
  Windows asks for your permission each time **Listen** is pressed, and Stop, closing the Studio or a crash end the
  capture with nothing left behind. Run as administrator nothing asks. Linux: usbmon, in the kernel; **Copy the commands**
  gives what makes it readable, and the Help gives what lasts.
- The port box is the one of Serial / USB, and a line under it says what can be heard (*listens to USB CDC · bus 2,
  device 5*) or why not, with what to do about it: **Get USBPcap…**, *USBPcap is not on this device yet* and unplugging it,
  **Copy the commands**. **Connect** reads **Listen**, then **Stop**; the pill reads
  *Listening · COM13 · USB CDC* on a blue tint of its own, and its tooltip says what is heard. A port that cannot be
  heard is refused with the reason, in red.
- The Monitor marks who said what: `->DEV` the other program's request, `DEV->` the device's answer, `??` bytes that are
  no EVRe frame, *(no request heard)* on an answer nobody was heard asking for.
- The table, the chart, the CSV and the Dump fill from the answers to the other program's reads, one chart point and
  one CSV row per round of its reads, for the registers that round read; heard AUTO_SEND frames, while they come, and
  fast blocks are taken as ever. A register it never reads
  stays `—`, with the tooltip *not read by the other program yet*. The status bar and the Polling card read *heard 120
  req/s*, the Auto send row *heard 100/s*.
- Everything that would send is disabled while listening, each control saying why: Poll, Allow writes, Quick write, the
  Monitor's request row, Auto send, a stream's Start, Read now, the Dump's Write…, a bus's presets and the API card. A running API is
  stopped and said in the Log. The engine and the link refuse whatever got past them.
- The signs of a capture that lost something (requests without an answer, a stream's numbers that skip) go to the pill's
  tooltip and to the Log, at most once a minute.
- A disabled primary button (Send, Write) now looks disabled in both themes: it kept its blue. Every line of the Monitor
  runs left to right in Arabic, the time and the mark first. A long reason in the pill wraps whole in a short sidebar too.

### Python package 1.0.1

- `evre.connect_serial` answers through an ST-LINK's virtual COM port: it set the port's timeout for each read, which on
  Windows reconfigures the port, and an answer arriving meanwhile was lost (1 read in 20 answered there).

## 1.3.0 (2026-10-29)

### EVRe Studio

- **One value to several registers.** Select several rw registers of one type on the Registers tab (Ctrl-click,
  Shift-click), then right-click one of them, **Write to 3 selected registers...**, or press **F2**, type and
  **Enter**, or use the quick-write panel under the table. A dialog lists every register with its value now and
  what it gets (encoded for each: its scale, its value names): a register that does not take the value is greyed with
  the reason, one past its map limits is noted and the button reads *Write 3 anyway*, danger registers are marked
  with one sentence for all. **Cancel** is the default. Each register is written and read back on its own, a refusal
  does not stop the others, and the Log keeps the values replaced in one summary line.
- The quick-write panel on several registers: its title names how many, the box starts with the value they all hold
  (*(several values)* while they differ), and a list under it shows each one's value as the polls bring it.
- On a bus with All devices shown, registers of several devices can be one bulk write: each to its own device (an
  acknowledged write each, no broadcast), with a Device column in the dialog.
- The Registers tab's right-click menu acts on every selected row, with the count: *Plot 3 registers*, *Read 3
  registers now* (each from its own device), *Copy 3 values*, *Remove 3 registers...* (it asks first; one undo
  step). A right-click on a row outside the selection selects that row alone first. Read now now asks the
  register's own device (with All devices shown it asked the selected one).
- A click on empty room, or Esc, clears a selection in every view: the Registers table (the detail line, the panel
  and the Dump follow), the Dump (a register lit by *Show in dump* stays no longer), the Map editor's table and
  checks, the bit fields, the value names, the chart's notes, the measurement table, the Monitor and the Log, the map
  settings' lists. In a dialog Esc still closes it.
- On the bit fields' strip the first click on a field after a register was shown picked nothing; it picks now.
- A disabled menu entry is muted and never highlighted under the mouse (every disabled entry in the Studio looked
  enabled, in both themes).
- The sidebar's link pill keeps its whole height when the device line under it takes three lines (*last seen: ...*
  and *the map is for 0x1002*); the Connection card grows for the line instead.
- In Arabic the Registers tab's detail line is right to left as a whole: its value and the several-selected hint
  read in order.

## 1.2.1 (2026-10-26)

### EVRe Studio

- On USB CDC the line under the Baud box now reads *USB CDC: the baud rate is not used* (it said *ignored on USB
  CDC*, which did not say what was ignored). It sits right under the box, as part of the Baud row, and in a narrow
  sidebar goes on two lines, never cut. The Baud box's tooltip says *Not used on USB CDC (see Link)*.
- The chart's CPU path (no graphics card, or on Linux) paints a noisy fast line's bars more than twice as fast: bars
  that share rows are drawn as one, the stroke the bars hide is left out, and what is left is drawn on the chart's
  threads. The picture is the same. At 225 % the longest frame with a full-height fast line went from 13 to 15 ms to
  about 5.5 ms.
- The GUI test's RAM checks (*no paint over 20 ms*) no longer fail now and then on a quiet Windows PC.

## 1.2.0 (2026-10-26)

### The map format `evre-map/1`

- `protocol.auto_send` (optional): the Auto send rates the device makes, `{ "max_hz": 1000, "tick_hz": 1000 }`.
  `max_hz` is the highest frame rate it delivers, `tick_hz` its timing resolution (a frame period is a whole number
  of ticks); both 40 to 8000. A device on a 1 ms tick declares 1000 / 1000; a device on an 8 kHz timer 8000 / 8000 or
  nothing. Without it every rate is offered, as before. The checker refuses a value out of range, a `max_hz` over
  `tick_hz` and limits that leave no rate, and warns when `max_hz` is not a rate the Studio offers.

### EVRe Studio

- Auto send offers only the rates the device makes, from its map: a device on a 1 ms tick gets 1000, 500, 250, 200,
  100, 50 and 40 Hz. A saved rate the map no longer allows falls to the next one below, never to a faster one, and the
  note under the rate says why. With a UART's baud limit too, the lower of the two wins and the note names it.
- What is asked against what comes: when the frames received stay more than 10 % under the rate asked for 2 s, the
  note says *only 700/s of 1000 Hz: the device, the link or the PC's load* in the warn colour, with the likely causes (the device's limit,
  the link, the PC's load); it waits 3 s after a start or a rate change. It works for maps that declare nothing.
- The Map editor's Protocol page: **Auto send top rate** and **Auto send tick**, and a live **Rates offered** row
  (*none: a value is out of range (40 to 8000)* when a value is too small). A change while Auto send is on asks the
  device again at a rate the new limits allow.
- Over USB CDC the connected pill reads *COM13 · USB CDC* (the baud rate means nothing there); a UART keeps
  *COM13 @ 115200*. While the link is USB CDC the Baud row is muted, with *ignored on USB CDC* under it; it stays
  editable for a switch to UART.
- In Arabic the Baud box's number, its placeholder and the text cursor sit at the left, and so do the rates in its
  list opened; the selected rate in that list is readable in the light theme. Rates per second (*700/s*) read the
  right way round in Arabic.
- The GUI test's Dump tick checks count the ticks Qt draws together in one paint (two ticks in one frame show the
  newer data) and fail on a tick never drawn, instead of failing now and then on a busy PC.

## 1.1.0 (2026-10-18)

### EVRe Studio

- The **Dump tab**: each block the Studio reads or writes, as the frames carry it. A card per block: the request and
  the reply as strips of named fields (START, SLAVE, FUNCTION, OFFSET, COUNT, DATA, CRC, END) with CRC OK or not, then
  the data as a hex grid where each register is a tinted chip, and the decoded values beside it; the mouse on a byte
  lights its register. Follow and Hold; polls, writes, Auto send and a manual READ each get their card.
- The Dump's grid has column labels `00` to `0F` over its bytes, so a row's address and a column give a byte's
  address without counting; the byte under the mouse lights its row and its column.
- A fast stream's newest block in the Dump tab: the reply nobody asked for, its header named (FIRST, COUNT, FLAGS with
  LOST, SPARE), the first and last records with their values to one raw step, Show all, and Copy as hex, CSV or a C
  array; the records lost since the last block shown are counted, never missed.
- The trigger: a dashed line down from the T flag while the view is held on a crossing, in the watched line's colour
  (a setting); it stays after a pan.
- The trigger's line box shows only lines it holds: when the watched line leaves the chart, the box reads *choose a
  line* and its tooltip says which line it waits for; plotted again, it comes back with its own level and edge.
- The recording's window reads right: no fps on its info line (it is drawn only on a change); the totals' column
  reads *Whole file* and the line over the table *totals over the file (59.9 s)* (no Clear there); the legend shows
  each line's latest sample in the view, so a part zoomed into shows its own values; the focus on the chart at open;
  no Smooth in its Display menu.
- A **File ▾** button (beside Lines in a recording's window, right of Display on the Chart tab): Copy picture, Save
  picture…, Export to CSV…, Open recording… and the recent recordings, until now on the chart's right-click alone.
- The splitter between the chart and the measure table has a handle that shows (a grip, lit under the mouse, the
  resize cursor, a tooltip); its place is kept, the Chart tab's and a recording's window's apart.
- A big RAM cut no longer holds a frame: the memory let go is given back to the system piece by piece, a big array
  in slices across frames, and a closed chart's memory on a thread of its own (closing a chart that held 3.6 GB took
  the window 2.2 s, now about 1 ms).
- The spectrum's rate just under 10000 Hz is written whole, never *1e+04*.
- Serial over USB CDC (a virtual COM port, where the baud rate is not the link's speed): Auto send is no longer slowed
  to fit the baud rate. A **Link** row under Baud says which kind the port is (*Auto: USB CDC* or *Auto: UART*, from
  its USB IDs; USB-to-UART cables and debug probes count as UART) and can be set by hand.
- The serial card reads right: a port's long name is cut with "…" and shown whole in its tooltip and its list; a
  failed or lost port says why in words (*COM10 is gone: unplugged or reset?*, *not found*, *busy or not allowed*),
  whole on two lines when needed, with the system's text in the tooltip and the Log; the device's ID after a lost link
  reads *last seen*; the Baud box takes any rate typed, 300 to 20000000, lists rates up to 12000000, and refuses what
  is not a rate.

### Docs

- Pictures of the Studio, light and dark, in the README, the Studio's README and STUDIO.md.

## 1.0.0 (2026-10-09)

The first public version of EVRe and the tools around it, under the Apache License 2.0.

### Protocol and device library

- EVRe protocol revision 1 (`docs/PROTOCOL.md`): frames, function codes, CRC-16/X-25, the reserved bank at
  `0xA000`, messages, errors, test vectors, the device API and a conformance checklist.
- The device library `lib/EVRe.h`, `lib/EVRe.cpp`; `lib/ports/stm32h7/malloc_lock.c` for newlib on Cortex-M7.
- Fast EVRe (`docs/PROTOCOL.md`, "Fast EVRe"), a layer above the protocol, not part of it: a device sends samples
  taken on its own clock in numbered blocks, as READ_RESP frames of a window of the device bank that nobody asked
  for; every lost record is counted. `lib/fast/evre_fast.*` builds a block's frame around the records where they
  lie (no copy, no heap), with the library's public names only.

### The map format `evre-map/1`

- The contract for every tool (`studio/docs/MAP_FORMAT.md`) and its JSON Schema (`studio/docs/evre-map-1.schema.json`).
- Registers with types, scale and offset, value names, special values, bit fields (with their own access), limits,
  defaults, write behaviour (action, write-1-to-clear), write-only access, persistence, notes; the device's ID, USB
  IDs, login register, protocol and group notes; overlays (`extends`).
- `streams` (optional): a device's fast streams, each its window, rate, enable and rate registers and the channels
  of one record; the checks refuse a window outside the device bank, over a register or another window, or too
  small for one record.
- The device's slave address (`slave`, 1 to 255; 0 is the broadcast address), and `plot`: `false` for a value that
  does not change with time (an ID, a version, a setting), which a host does not offer as a line on a chart.

### EVRe Studio

- Live registers over TCP or serial, decoded fields, quick write with a datasheet-style bit view, safe writes
  (Allow writes, danger confirmation, limits, changed-while-editing), an oscilloscope-style chart with cursors,
  measurements and math lines, CSV recording, a frame monitor, an event log, and an API for Python, MATLAB and
  LabVIEW (JSON lines and EVRe pass-through).
- The Map editor: a map made from nothing or changed without touching JSON (bulk edits, copy and paste, undo and
  redo, value names and bit fields on a bit strip, live checks, a live preview); a save changes a file only where
  it was edited.
- Several devices on one link (RS-485, a gateway): a bus file (`evre-bus/1`) puts each at its slave address; their
  registers are named after them in the table, chart, CSV and API; a device that stops answering goes offline
  without slowing the others. Broadcast writes, where the map allows them, read back from each device.
- Auto send: a device that can sends its read-only block by itself at a set rate (40 to 4000 a second); each frame is
  one chart point and one CSV row; switched off on the device at Disconnect.
- Fast streams (Fast EVRe): the sidebar's card starts and stops a map's streams (their enable registers), counts the
  blocks, shows the samples a second as fitted to the Studio's clock with the correction in ppm, and the samples
  lost; CONFIG read every 100 ms meanwhile; off on the device at Disconnect, on again after a lost link.
- Fast lines: a stream's channels on the chart (a Plot tick in the card), every record at its own time, from an hour
  down to 10 us; a view costs its pixel columns, not its records (summaries of 256 and 4096 records), so a spike of
  one record in millions shows at every zoom; the line broken where records were lost, the gap's tooltip counting
  them; the records kept as they came, a few bytes each, within the chart's RAM; time labels below a millisecond.
- Fast lines measured as any line: the Measure table from the summaries (an hour at a million records a second within
  a frame), nothing across a gap; totals since Clear; the histogram; the spectrum of the records as they are (even
  steps, over the longest part without a gap); the trigger (never across a gap); Export to CSV, a row per record.
- Fast streams recorded: while a CSV records, each stream's blocks as they came beside it (`run.ADC.evrs`); the
  recording window opens a CSV with its streams' recordings, or a `.evrs` alone, the file mapped (larger than the RAM
  too), a file cut off up to its last whole piece. `evre.read_recording` in the Python package.
- Fast streams in the Map editor (Map settings, a Streams page: the window, rate, enable and rate registers and the
  channels, the map's checks live), in the exports (Markdown, C header, Python module), in `evre check --writes` (a
  stream starts with START, its numbers follow, its rate within 2 %, it stops) and live in Python (`dev.stream`).
- The Fast streams card: a stream's name as the row's title, "Start stream" / "Stop stream", the card before Polling
  and recording; the Map settings' channel table with columns that fit their words.
- Fast lines at 60 frames a second: a view moved by a few columns keeps the columns it had and bins only the new
  ones, the memory strip binned at most once a second, and the timing aid (`EVRE_PERF_LOG`) counting the fast
  columns binned and the grid's time.
- The window's thread held (a dialog closed with its title bar's X, a title-bar button pressed): the Chart tab's
  dialogs open and close without the desktop's animations, and the fast blocks queued meanwhile are taken over
  the next frames (at most about 8 ms a frame, the chart painting first), so no frame pays for the whole pile.
- The chart for many fast lines: min/max summaries of 8 to 4096 samples, binning and drawing on several threads, a
  RAM budget the samples keep to (with a note of what the Memory set needs), at most 64 lines at 1000 samples a
  second (fewer at faster rates), the plot drawn by a dedicated graphics card when there is one, or a card picked by
  name (Windows: Direct3D 11, shown as a layer of the window; 64 lines of 1000 Hz at 60 frames a second on a 4K
  screen), the values of every line beside the mouse, and a Display menu: Normalise, Smooth, Hover values, and who
  draws (a card by name, or the CPU).
- The recording's window: it opens with its lines, their values and its Y range at once (with Measure on too), a
  change is painted when no more frames come, made bigger it is painted whole (on a card, a frame the system let go
  is drawn again: no black bar over the new part), its Window and Y range row packed, and the theme switch reaches it.
- A recording with fast streams: the window says when a stream's samples end before the CSV's last row (each file is
  written as it comes), Normalise ranges a line with its values at the view's edges too (one sample in a short view
  no longer jumps off the plot), and the info line says *idle* when a held view paints nothing. Its **Lines** is a
  checklist of every line, grouped (registers, each stream's channels, math), with All, None, a search and the
  count on the button; the lines unticked are kept for the next recording. A stream's **Log** tick chooses whether
  a CSV recording writes it beside it; each stream's row is headed by its name, channels and rate on one line. A
  recent recording whose file is gone is greyed, *(not found)*, and a click takes it off; **Clear the list**.
- The chart's readouts: standard deviation and peak-to-peak beside RMS, a column chooser on the Measure table, each
  line's total since Clear (value x time, in hour units: Ah, Wh), and a Log Y range with decade lines.
- Lanes: one plot per unit, stacked, each with its own Y range; lanes that do not fit scroll, fold to a strip with
  their values, are resized by dragging the border between them, and are listed in a lane menu on the toolbar.
- Pictures and files: copy or save the chart as a picture, export the view or A -> B to CSV, notes at a time on the
  chart (saved beside a recording), and a recording opened in a window of its own (also by dropping the file on the
  window, or from the recent list).
- Histogram and spectrum of a line over A -> B or the view, each in its own window with a cursor readout.
- The trigger: each line its own level and edge, set in its lane by dragging the level; Auto, Normal and Single
  with Run and Stop, a hold-off, a trigger position you drag, Force and Arm; the crossing found among every record
  for fast lines. Its state is said in steady words, and below 100 ms the chart locks on the busiest line by itself
  (Auto, short window), marked in its own colour.
- Short windows: below 1 s the time grid is in divisions, labelled from the right edge or from the trigger point,
  with a "1 ms/div" readout; the wheel zooms in 1-2-5 steps; the cursors stay where they were put on the grid and
  read the wave moving under them (A at -3.20 ms, B at T +1.75 ms; Shift snaps to a tenth of a division).
- Long memory: older fast records kept as summaries of 256 records (the Older samples setting), so a stream of a
  million records a second keeps far more time in the same RAM; the newest part keeps every record.
- The RAM budget against the free memory: the chart keeps to less when the PC has less free, and says so, so it
  trims before Windows pages; a budget cut is released in slices, so the chart never stops for it. At most 64
  lines, polled, fast and math together.
- Fast math lines: a formula over one stream's channels is computed for every record, with registers in it held at
  their last polled value; it is drawn, measured, triggered, exported and recorded as a fast line.
- A stopped stream is said on the chart ("ADC stopped · last record 14:03:12.345", its values greyed), the live
  view goes on with the clock, and the stream's header gives its measured rate (the rate set while it is off).
- The window in Arabic (right-to-left) or English, the Help included; numbers, units and register names stay left
  to right, in tables too.
- Formula completion in the math line dialog: register names and functions as you type.
- Fast streams in the API, reading only (no write switch): `list` names the map's streams and their channels
  (`ADC.I_LOAD`: unit, rate, on or off); `get` of a channel its newest record and that record's time; `stream` of
  channels a line of each period's min, max and mean (`period_ms`, 10 ms at least) beside the registers' samples; on
  port 1219 a client that writes a stream's enable register gets its blocks as the device sent them, and while the
  Studio streams it nothing reaches the device. `--fast NAME` starts streams once connected.
- Exports: a Markdown specification, a C header, a Python module, CSV; CSV import.
- The device table: the map as the device side for `lib/EVRe.h` (packed read-only and read-write images, their
  offsets checked at compile time, the defaults as start values, a bind function, a limits check); a map the
  library cannot serve (a read-only register above a writable one, a register outside `0xD000..0xDFFF`) is refused
  with the registers in the way.
- Installers: a Windows installer (per user, no administrator) and a portable zip, a Linux AppImage, and the
  command-line tools for Linux, made by the release workflow; the teknile mark as the program's icon.

### Tools

- `evre`: validate, export, info, read, dump, watch, write, broadcast and check a device against its map, from a
  terminal or CI; a bus of devices by its bus file.
- `evre-sim`: a map served as a device over TCP, behaving as the map says; its fast streams too.
- `evre record`: a fast stream's blocks into a `.evrs` file, as they came, with time marks.
- `evre` for Python (`studio/python`): a device by register name with its map, standard library only. An answer is
  matched by its slave, offset and count, so a frame the device sends by itself is never taken for one.
  `evre.connect_studio()`: EVRe Studio's JSON API, a fast stream's channels as each period's min, max and mean.

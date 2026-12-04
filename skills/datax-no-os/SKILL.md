---
name: datax-no-os
description: Build, flash and run a CAPI app on an ADI-supported evaluation board, and show it working. Asks which board family (Alif DK-B1 or DK-E8 with a Click board, Maxim MAX78000FTHR or MAX32655FTHR with a Pmod, STM32 NUCLEO with the CN0414) and which board and Click, Pmod or CN0414 is fitted, then hands over to that family's skill (datax-capi-alif, datax-capi-maxim, datax-capi-stm32), which builds a console app that prints the sensor values, flashes it and shows the values in the terminal. It builds an IIO device (libiio, Scopy) only when the user asks for one. Use when the user asks what to try on these boards, or asks to read a sensor, build, flash or run something on one of them with CAPI, including IIO, libiio, iio_info or Scopy. Do NOT use for Zephyr applications, Linux drivers, other boards or other Click or Pmod boards.
license: Apache-2.0
compatibility: Linux host (arm64 or x86-64) with a CAPI workspace ($CAPI_WORKSPACE, holding capi, the capi-* platform packages and no-OS-click), the Arm GNU toolchain, cmake, ninja, OpenOCD, the Alif SETOOLS (x86-64; through box64 on arm64), STM32CubeMX and libiio 1.x host tools. Needs the family skills datax-capi-alif, datax-capi-maxim and datax-capi-stm32 installed next to it. Needs no network access. The board is plugged into the host, and the user is at the board to set switches, fit Click or Pmod boards and press RESET.
metadata:
  displayName: "CAPI on Alif, Maxim and STM32 boards (ADI DataX™)"
  program: datax
  version: "2.0.0"
  home: "no-OS-click/skills/datax-no-os"
  owner: "@stolniceanuiustin"
  maintainers: "@stolniceanuiustin @Nicolae-daniel-Deaconescu_adi"
---

# CAPI on Alif, Maxim and STM32 boards (ADI DataX™)

The entry point. This skill picks the board family and hands over to that family's skill, which
has the setup, build, flash and run steps for its boards. By default the app prints the sensor
values in the terminal. IIO is built only when the user asks for it (IIO, libiio, `iio_info`,
`iio_attr` or Scopy), inside the family's skill.

Each skill lives in the ADI repo it belongs to and is installed next to the others:

| Skill | Home repo | What it covers |
|---|---|---|
| `datax-no-os` (this one) | `no-OS-click` | picking the family, the output contract, the `serial-log` viewer |
| `datax-capi-alif` | `capi-alif` | Alif DK-B1, DK-E8 with Click boards, including the IIO device app |
| `datax-capi-maxim` | `capi-maxim` | Maxim MAX78000FTHR, MAX32655FTHR with Pmods; an IIO app for the ADXL355 or the AD5592R on request |
| `datax-capi-stm32` | `capi-stm32` | STM32 NUCLEO with the CN0414, on the console; over IIO on request |

Assume the user is not an experienced embedded developer: before each step say in one plain
sentence what it does, name the exact cable, switch, jumper or button, show the commands you run,
and report outcomes rather than raw output.

`SKILL_DIR` is the folder holding this file (normally `~/.claude/skills/datax-no-os`). The CAPI
workspace is `$CAPI_WORKSPACE`.

## Output contract

The first line of the final answer is one of:

```
ADI DATAX CAPI: READY - <family> <board> <app>, <one reading line>
ADI DATAX CAPI: INCOMPLETE - <first step that failed or was skipped>
```

What counts as READY is in the family's skill.

## 1. Pick the family

Ask the family as a multiple-choice question, **every run**, even when the user already named a
board. Do not ask what to build: the app prints the sensor values in the terminal, unless the
user asked for something else in their request (IIO, a tilt, an LED, ...), which you then do.
Use your harness's multiple-choice question feature with exactly these options and do not ask in
free text. If the harness has no such feature, show the list numbered and ask for the number.

**Family:** `Alif` (DK-B1, DK-E8), `Maxim` (MAX78000FTHR, MAX32655FTHR), `STM32` (NUCLEO-F756ZG,
NUCLEO-F767ZI, NUCLEO-H563ZI, NUCLEO-H753ZI).

## 2. Hand over to the family's skill

Load the family's skill (with your harness's skill tool; without one, read its `SKILL.md`, which is
installed next to this skill's folder) and follow it from its first section. It asks the board and
the app, and says how to set up, build, flash and show the result. If that skill is not installed,
report `INCOMPLETE - skill <skill> missing` and stop.

| Family | Skill | Default app (values printed in the terminal) | IIO, only when the user asks |
|---|---|---|---|
| Alif | `datax-capi-alif` | the Click's readout (ISO ADC 2, Surface Temp 2, Accel 22) | `datax-capi-alif/references/alif-iio.md` |
| Maxim | `datax-capi-maxim` | the Pmod's readout (ADXL355 acceleration; AD5592R all eight channels and the temperature) | ADXL355 and AD5592R (`datax-capi-maxim`, the Pmod's README) |
| STM32 | `datax-capi-stm32` | the CN0414 (AD4111) voltages | the same app over IIO |

**Questions never end with a confirmation.** Every multiple-choice question is asked on its own
(one question per call), and once the last one is answered the work starts at once: no recap, no
"shall I start?", no review screen. The family is asked here, then the family's skill asks its
board and the Click, Pmod or CN0414 that is fitted.

**Every family works the same way.** Ask only the hardware: the family here, then the board and
the Click or Pmod in the family's skill. Never ask which app to build: the default app prints the
values on the terminal. Then tell the user the physical setup once, in one message, and carry on
as if it is done: the checks in the family's skill show when something is wrong, and only then do
you tell the user what to change. Find out whether a cable is in, a board is seated or a jumper is
set from what the checks return, and read the result yourself from `~/serial.log` or the tool's
output, with commands that end by themselves. Choosing a board is the go-ahead to flash. The one
other question is yes or no before overwriting an existing app folder.

**The exception: a family's confirmation gates.** The cable, Click, Pmod and jumper are assumed done,
but a switch the user must move or a RESET they must press during the run is not: where a family's
skill has a gate (the Alif skill does: "The confirmation gate"), ask the gate (a `Done` question) and wait.

The app code is not shipped; each family's skill has READMEs in its own `assets/apps/` (for example
`datax-capi-alif/assets/apps/`) that say how to write it.

**IIO.** Go to it only when the user named IIO, libiio, `iio_info`, `iio_attr` or Scopy. On Alif
the app is `IIO device`; on STM32 it is the CN0414 app served over IIO; on Maxim it is the IIO app
with the ADXL355 or the AD5592R Pmod.
For a plain request such as "read the sensor", use the console app and do not go on to IIO by
yourself. Every IIO app ends with "Show an IIO device in Scopy" below.

## The console viewer: one script

`serial-log` shows the board's console in the user's own terminal and appends it to
`~/serial.log`, which you read. It is the command for `SKILL_DIR/scripts/serial-log.sh`, the only
copy of the script; if the shell says `command not found`, have the user run the script by its
full path. It finds the board's serial port by itself, so the user types just `serial-log`; with several
USB serial ports it takes the one plugged in last. Only when two boards are plugged in and it
follows the wrong one, the user gives the port: `serial-log <port>`, for example
`serial-log /dev/ttyACM1`. Do not open the serial port yourself,
and ask the user to close any other serial terminal on the port first: two readers split the
text. IIO apps are the exception: the UART carries the IIO protocol, so nothing else may read
the port. **You close the serial connection yourself** before any IIO client touches the port:

```bash
bash SKILL_DIR/scripts/free-port.sh <port>
```

It pauses the user's `serial-log` (it releases the port within a second and its window stays open),
closes any other plain serial reader (`cat`, `tio`, `picocom`, `minicom`, `screen`), and prints
`port free`. If it prints what still holds the port, tell the user which program to close, unless
it is `serial-log` or Scopy: those two you close yourself (next paragraph). Resume the console later
(after an IIO app is replaced by a console app) with `rm -f ~/.serial-log.pause`.

**`serial-log` and Scopy never share the port: always close the one that is in the way of the
other, yourself, without asking.** `serial-log` and Scopy are the user's own programs, and closing
one is safe: `serial-log` leaves `~/serial.log` as it is, and Scopy is started again for the next
IIO app.

- **Before Scopy (an IIO app):** close `serial-log`. Pausing it was seen not to be enough: Scopy
  hangs when it adds the device while `serial-log` runs, even paused.
- **Before reading a console app (including hello world):** close Scopy if it holds the board's
  port. Two readers split the text and the start-up banner is lost.
- **Any other time one of them holds the port** and the next step needs it free (a flash by a
  tool that opens the port, `iio_info`, `iio_attr`): close it the same way.

Close them with commands that cannot match your own shell. **Never `pkill -f serial-log`**: the
pattern is also in the text of your own command, and it kills your shell. Anchor it instead:

```bash
# serial-log: its shell scripts run as "bash .../serial-log" (several processes)
for pid in $(pgrep -f '^bash [^ ]*serial-log(\.sh)?( |$)'); do [ "$pid" != "$$" ] && kill $pid; done

# Scopy: only a Scopy that holds the board's port
for pid in $(fuser <port> 2>/dev/null | tr -s ' ' '\n' | grep -E '^[0-9]+$'); do
  [ "$(ps -o comm= -p $pid)" = scopy ] && { echo "closing Scopy (pid $pid)"; kill $pid; }
done

sleep 2; fuser -v <port>; pgrep -af '^bash [^ ]*serial-log'    # neither is listed any more
```

`kill` (a normal close) is enough; use `kill -9` only if it is still there after 5 seconds. Touch
no other program this way, and no Scopy that does not hold the port. Then tell the user in one line
what you closed and why (their `serial-log` window ends and they can type `serial-log` again for a
console app; Scopy is started again for the next IIO app). For a console app, once the port is free
remove the pause file (`rm -f ~/.serial-log.pause`) and reset the board so the banner is not missed.

## Show an IIO device in Scopy

Every IIO app ends here, once the family's skill has seen the device with `iio_info` and read a
value. Start Scopy for the user, connected to the board; do not skip this step, and do not start it
before the device answered.

1. **Free the port.** Scopy needs the board's serial port to itself: run
   `bash SKILL_DIR/scripts/free-port.sh <port>` (it closes the serial connection by itself), then
   run no `iio_info`, `iio_attr` or `watch` on the port from now on. Then **close `serial-log`
yourself** (see above; do not ask the user, and do not rely on a paused one), and look for other
holders with `fuser -v <port>`. Do not rely on `ps` alone to see whether `serial-log` is running:
use the anchored `pgrep` above.
2. **Start Scopy yourself, connected.** Scopy runs a script at start with `-s <script.js>`. A
   connect script has three lines (`<uri>` is `serial:<port>,<baud>,8n1`, with the resolved port;
   `<baud>` is the family's, usually 115200):

   ```js
   var id = scopy.addDevice("<uri>");
   scopy.connectDevice(id);
   returnToApplication();
   ```

   The host's instructions say where Scopy and its default script `con.js` are (next to the Scopy
   executable). Then:
   - **Do not start a second Scopy.** If `fuser -v <port>` or `pgrep -af scopy` shows one running,
     it is the user's: do not start another (two fight over the port). Say it is already running.
   - **Check the port in the script** against `<port>`. If it is the same, use the script as it
     is. If it differs, **never edit the default script**: write a new file next to it named after
     the connection, for example `con-ttyACM1.js` for `/dev/ttyACM1` (one file per port, reuse it
     the next time), and use that.
   - **Launch it in the background**, from the folder holding the script:
     `cd <scopy folder> && DISPLAY=:0 nohup ./Scopy.AppImage -s <script.js> >/dev/null 2>&1 &`
   - If the host has no connect script or Scopy cannot be started this way, ask the user to
     double-click the **Scopy** icon on the desktop and connect by hand, as in 5.
3. **Tell the user** in one message what to expect, with `<device>` and `<channel>` filled in:

   > Scopy is opening and connects to the board by itself. When it is up, open the **Debugger**
   > (IIO explorer): pick the device `<device>`, a channel such as `<channel>`, and read its `raw`
   > value. The **Data Logger** shows values over time.

   For a device with no buffer (the family's skill or the part's README says so), the
   oscilloscope-style ADC tool may not list it: say so, and point to the Debugger and the Data
   Logger. Value = (raw + offset) × scale.
4. **Ask what they see**, as a multiple-choice question: `I see the device and its values`,
   `Scopy connected but shows no device`, `Scopy cannot connect`, `I did not open Scopy`. You
   cannot see Scopy's window: never report a Scopy result the user did not give you.
5. **If Scopy cannot connect or shows no device:** check that `serial-log` is stopped, that no
   other program holds the port (`fuser -v <port>`) and that the URI in the script is exactly
   `serial:<port>,<baud>,8n1`. Then have the user connect by hand: **+** (add a device) on the
   Home page, type that URI, add it, click **Connect** on its card. If it still fails, ask them to
   close Scopy (to free the port) and run the family's `iio_info` check once more. If that works,
   the firmware is fine: say what Scopy showed, and tell the user they can keep reading values with
   `iio_attr -u serial:<port>,<baud>,8n1 -c <device> <channel> raw`. If it does not, go back to
   the family skill's "if something fails".
6. **Report** what the user said in the family's report, as "Scopy: <their answer>".

## 3. Report

Start with the contract line, then what the family's skill asks for: the board, the app, the
build result, whether it was flashed, a few console or `iio_info` lines with what they mean, for
an IIO app what the user saw in Scopy, what was not tested in this run, and the switch positions
the board was left in.

## Fallback

- A prerequisite is missing (a repo, a tool, a vendor file): say which one and stop. Do not
  install, clone or pull anything yourself.
- The hardware never answers after the fixes in the family's skill: report `INCOMPLETE` with the
  step and the last lines you saw. Never invent a reading.

## Limitations

- Only the boards, Click boards and Pmods listed above, one at a time. Nothing else is covered.
- IIO is covered on the Alif boards, on the STM32 NUCLEO boards (the CN0414) and on the Maxim
  boards with the ADXL355 or the AD5592R Pmod. The validated combinations are in
  `$CAPI_WORKSPACE/no-OS-click/examples/iio/README.md` and in each board's README.
- Hello world is a separate skill, `datax-capi-hello-world`; this one does not start it.
- Expects the CAPI workspace layout above, with its environment (`CAPI_WORKSPACE`, `CAPI_DIR` and
  the family's SDK paths) set in the login shell.
- Needs the user at the board for the setup, the switch changes and the RESET presses.

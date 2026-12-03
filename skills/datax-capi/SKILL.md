---
name: datax-capi
description: Build, flash and run a CAPI app for ADI DataX™ on an ADI-supported evaluation board, and show it working. Asks which board family (Alif DK-B1 or DK-E8 with a Click board, Maxim MAX78000FTHR or MAX32655FTHR with a Pmod, STM32 NUCLEO with the CN0414) and which app (a sensor readout, an IIO device read with libiio, hello world, or an app made to what the user asks), then hands over to that family's skill (datax-capi-alif, datax-capi-maxim, datax-capi-stm32), which builds it with CAPI and no-OS-click, flashes it and shows it running on the board console or in iio_info. Use when the user asks what to try on these boards, or asks to read a sensor, build, flash or run something on one of them with CAPI, including IIO, libiio, iio_info or Scopy. Do NOT use for Zephyr applications, Linux drivers, other boards or other Click or Pmod boards.
license: Apache-2.0
compatibility: Linux host (arm64 or x86-64) with a CAPI workspace ($CAPI_WORKSPACE, holding capi, the capi-* platform packages and no-OS-click), the Arm GNU toolchain, cmake, ninja, OpenOCD, the Alif SETOOLS (x86-64; through box64 on arm64), STM32CubeMX and libiio 1.x host tools. Needs the family skills datax-capi-alif, datax-capi-maxim and datax-capi-stm32 installed next to it. Needs no network access. The board is plugged into the host, and the user is at the board to set switches, fit Click or Pmod boards and press RESET.
metadata:
  displayName: "CAPI on Alif, Maxim and STM32 boards (ADI DataX™)"
  program: datax
  version: "1.3.0"
  home: "no-OS-click/skills/datax-capi"
  owner: "@stolniceanuiustin"
  maintainers: "@stolniceanuiustin"
---

# ADI DataX™ CAPI on Alif, Maxim and STM32 boards

The entry point. This skill picks the board family and hands over to that family's skill, which
has the setup, build, flash and run steps for its boards. IIO is an app the user can choose on the
boards that support it, inside the family's skill.

Each skill lives in the ADI repo it belongs to and is installed next to the others:

| Skill | Home repo | What it covers |
|---|---|---|
| `datax-capi` (this one) | `no-OS-click` | picking the family, the output contract, the `serial-log` viewer |
| `datax-capi-alif` | `capi-alif` | Alif DK-B1, DK-E8 with Click boards, including the IIO device app |
| `datax-capi-maxim` | `capi-maxim` | Maxim MAX78000FTHR, MAX32655FTHR with Pmods, including an IIO app for the ADXL355 |
| `datax-capi-stm32` | `capi-stm32` | STM32 NUCLEO with the CN0414, over IIO or on the console |

Assume the user is not an experienced embedded developer: before each step say in one plain
sentence what it does, name the exact cable, switch, jumper or button, show the commands you run,
and report outcomes rather than raw output.

`SKILL_DIR` is the folder holding this file (normally `~/.claude/skills/datax-capi`). The CAPI
workspace is `$CAPI_WORKSPACE`.

## Output contract

The first line of the final answer is one of:

```
ADI DATAX CAPI: READY - <family> <board> <app>, <one reading line>
ADI DATAX CAPI: INCOMPLETE - <first step that failed or was skipped>
```

What counts as READY is in the family's skill.

## 1. Pick the family

Ask this as a multiple-choice question, **every run**, even when the user already named a board.
Use your harness's multiple-choice question feature with exactly these options and do not ask in
free text. If the harness has no such feature, show the list numbered and ask for the number.

**Family:** `Alif` (DK-B1, DK-E8), `Maxim` (MAX78000FTHR, MAX32655FTHR), `STM32` (NUCLEO-F756ZG,
NUCLEO-F767ZI, NUCLEO-H563ZI, NUCLEO-H753ZI).

## 2. Hand over to the family's skill

Load the family's skill (with your harness's skill tool; without one, read its `SKILL.md`, which is
installed next to this skill's folder) and follow it from its first section. It asks the board and
the app, and says how to set up, build, flash and show the result. If that skill is not installed,
report `INCOMPLETE - skill <skill> missing` and stop.

| Family | Skill | Apps it offers | IIO |
|---|---|---|---|
| Alif | `datax-capi-alif` | Click readout (ISO ADC 2, Surface Temp 2, Accel 22), IIO device, hello world | its references/alif-iio.md |
| Maxim | `datax-capi-maxim` | an app made to what the user asks, with an ADXL355 or AD5592R Pmod | ADXL355 only, written by the skill (not yet run); AD5592R console only |
| STM32 | `datax-capi-stm32` | the CN0414 (AD4111) over IIO, or on the console | the default app |

**Every family works the same way.** Ask only the configuration: the family here, then the board
and the app in the family's skill. Then tell the user the physical setup once, in one message, and
carry on as if it is done: the checks in the family's skill show when something is wrong, and only
then do you tell the user what to change. Find out whether a cable is in, a board is seated or a
jumper is set from what the checks return, and read the result yourself from `~/serial.log` or the
tool's output, with commands that end by themselves. Choosing a board and an app is the go-ahead
to flash. The one other question is yes or no before overwriting an existing app folder.

The app code is not shipped; each family's skill has READMEs in its own assets/apps/ folder that
say how to write it.

**IIO.** Go to it only when the user chose it or named IIO, libiio, `iio_info`, `iio_attr` or
Scopy. On Alif choose the app `IIO device`; on STM32 it is the default app; on Maxim it is the IIO app
with the ADXL355 Pmod (with the AD5592R say it is not covered and offer the console app). For a plain request such as "read the sensor", use the console
app and do not go on to IIO by yourself. Every IIO app ends with "Show an IIO device in Scopy" below.

## The console viewer: one script

`serial-log` shows the board's console in the user's own terminal and appends it to
`~/serial.log`, which you read. It is the command for `SKILL_DIR/scripts/serial-log.sh`, the only
copy of the script; if the shell says `command not found`, have the user run the script by its
full path. It takes an optional port, default `/dev/ttyACM0`: `serial-log <port>`, for example
`serial-log /dev/ttyACM1` when two boards are plugged in. Do not open the serial port yourself,
and ask the user to close any other serial terminal on the port first: two readers split the
text. IIO apps are the exception: the UART carries the IIO protocol, so nothing may run
`serial-log` on it (the family's skill says so).

## Show an IIO device in Scopy

Every IIO app ends here, once the family's skill has seen the device with `iio_info` and read a
value. Prompt the user to open Scopy; do not skip this step, and do not start it before the
device answered.

1. **Free the port.** Scopy needs the board's serial port to itself: run no `iio_info`,
   `iio_attr` or `watch` on it from now on, and make sure no serial terminal is open on it.
2. **Prompt the user**, in one message, with the URI filled in (`<port>` is the resolved port,
   for example `/dev/ttyACM0`; `<baud>` is the family's, usually 115200):

   > Now open **Scopy** to see the board's values.
   > 1. Start Scopy. If it shows a list of devices, click **+** (add a device).
   > 2. Enter the URI `serial:<port>,<baud>,8n1` (or choose the serial port `<port>` at `<baud>`
   >    baud), then add the device and click **Connect**.
   > 3. Open the **Debugger** (IIO explorer): pick the device `<device>`, a channel such as
   >    `<channel>`, and read its `raw` value. The **Data Logger** shows values over time.

   For a device with no buffer (the family's skill or the part's README says so), the
   oscilloscope-style ADC tool may not list it: say so, and point to the Debugger and the Data
   Logger. Value = (raw + offset) × scale.
3. **Ask what they see**, as a multiple-choice question: `I see the device and its values`,
   `Scopy connected but shows no device`, `Scopy cannot connect`, `I did not open Scopy`. You
   cannot see Scopy's window: never report a Scopy result the user did not give you.
4. **If Scopy cannot connect or shows no device:** check with the user that the URI is exactly
   `serial:<port>,<baud>,8n1` and that no other program has the port open, and have them try
   again. If it still fails, ask them to close Scopy (to free the port) and run the family's
   `iio_info` check once more. If that works, the firmware is fine: say what Scopy showed, and
   tell the user they can keep reading values with
   `iio_attr -u serial:<port>,<baud>,8n1 -c <device> <channel> raw`. If it does not, go back to
   the family skill's "if something fails".
5. **Report** what the user said in the family's report, as "Scopy: <their answer>".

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
  boards with the ADXL355 Pmod (not with the AD5592R). What has been run on which board is in `$CAPI_WORKSPACE/no-OS-click/examples/iio/README.md`
  and in each board's README.
- Expects the CAPI workspace layout above, with its environment (`CAPI_WORKSPACE`, `CAPI_DIR` and
  the family's SDK paths) set in the login shell.
- Needs the user at the board for the setup, the switch changes and the RESET presses.

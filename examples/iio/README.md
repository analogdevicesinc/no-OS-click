# iio

One firmware that serves whichever supported Click is in the socket as an IIO device, over the
console UART, for a libiio client on the host.

Nothing is printed on the console: the UART carries the IIO protocol, and a libiio client
(`iio_info`, `iio_attr`) reads the values. The firmware probes the Click once at start-up, so the
same build serves every Click below without a rebuild.

## What it serves

| Click | IIO device | Channels | Bus the firmware tries |
|---|---|---|---|
| Surface Temp 2 | `adt7420` | `temp` | I2C, address 0x48 only |
| Accel (ADXL345) | `adxl345` | `accel_x`, `accel_y`, `accel_z` | I2C at 0x1D and 0x53, then SPI (the Click's COMM SEL jumpers choose) |
| Accel 22 | `adxl367` | `accel_x`, `accel_y`, `accel_z` | I2C at 0x1D and 0x53, then SPI. This Click answers on SPI only |
| ISO ADC 2 | `ad7091r` | `voltage0` | SPI, CONVST on the socket RST pin, 2.5 V internal reference |

Every channel has `raw`, `scale` and `offset`. Value = (raw + offset) x scale. The AD7091R has no
ID register, so `ad7091r` is listed whenever no accelerometer took the SPI bus, **also with no ISO
ADC 2 Click fitted**; its readings mean something only with that Click in the socket.

The drivers' own READMEs (`drivers/<class>/<part>/README.md`) have the Click wiring, jumpers and
expected readings.

## Reading it

You need libiio 1.0 host tools with the serial backend. Debian's libiio 0.26 cannot open this
firmware's context; `iio_info -V` shows which one is first on `PATH`.

```bash
iio_info -u serial:/dev/ttyACM0,115200,8n1
```

The URI is the `serial:` backend, the board's port, 115200 baud, 8 data bits, no parity, 1 stop
bit. Then read one value, `-c <device> <channel> <attribute>`:

```bash
URI=serial:/dev/ttyACM0,115200,8n1
iio_attr -u $URI -c adt7420 temp raw
iio_attr -u $URI -c adxl367 accel_z raw
iio_attr -u $URI -c ad7091r voltage0 raw
```

Rough checks, Click flat on the table at room temperature: temperature near the room's,
`accel_z` near 9.8 m/s^2 with x and y near 0 (the ADXL367's `scale` is m/s^2 per LSB),
`voltage0` following the ADC input.

- **One reader on the port.** Close every serial terminal on the port first. A second reader eats
  part of the protocol and the client times out. Run one client at a time.
- **The first call after a RESET** often ends with `serial_read_data has timed out`. Retry after
  a few seconds.
- **Scopy** 2.3 or newer (built on libiio 1.x) opens this firmware with the same URI
  (`serial:<port>,115200,8n1`). Nothing else may hold the port while it is connected.

### Changing the Click

No rebuild and no reflash. Let any `iio_*` command finish, unplug the board's USB cable (do not
swap a Click on a powered board), press the new Click in fully with its notch matching the socket,
plug the USB back in and press RESET. The probe runs only at start-up, so a RESET or power cycle
is needed after any Click change.

## Alif DK-B1 and DK-E8

Board setup (USB port, SW4, socket jumper, SETOOLS setting) is in
`capi-alif/boards/<board>/README.md`.

### Build

The Arm GNU toolchain must come first on `PATH`: the Debian compiler cannot build this example.
`LIBIIO_DIR` points at the CAPI port of libiio (the checkout that contains `capi/`).

```bash
export CAPI_DIR=$CAPI_WORKSPACE/capi
export ALIF_SETOOLS_PATH=$CAPI_WORKSPACE/setools/app-release-exec-linux
export ALIF_CMSIS_DFP_PATH=$CAPI_WORKSPACE/alif_ensemble-cmsis-dfp CMSIS_6_PATH=$CAPI_WORKSPACE/CMSIS_6
export PATH=/opt/arm-gnu-toolchain/bin:$PATH
export LIBIIO_DIR=$CAPI_WORKSPACE/libiio
cd $CAPI_WORKSPACE/no-OS-click/examples/iio
cmake --preset <preset> --fresh
cmake --build <build dir>
```

| Board | Preset | Build dir |
|---|---|---|
| DK-B1 | `dk-b1-rtss-he` | `build-alif/dk-b1` |
| DK-E8 | `dk-e8-rtss-hp` (**HP only**) | `build-alif/rtss_hp` |

Output: `<build dir>/no_os_click_iio.elf` and `.bin`. The linker warnings `_read is not
implemented` and `LOAD segment with RWX permissions` are harmless.

- **`--fresh` matters:** a build dir remembers its compiler, so after changing `PATH` a plain
  build keeps failing or does nothing. The configure output must say
  `Check for working C compiler: /opt/arm-gnu-toolchain/bin/...`.
- With `libiio`, `alif_ensemble-cmsis-dfp` and `CMSIS_6` in the workspace, configure downloads
  nothing. If its output says `cloning`, the workspace is missing a checkout.
- **DK-E8: build only `rtss_hp`.** With a `build-alif/rtss_he` the flash writes it too, both
  cores talk on the UART, and the IIO link breaks. Remove it first.

### Flash and run

Flash with `cmake --build <build dir> --target flash`, SW4 on SE, pressing RESET once when the
tool asks. The flash tool leaves a serial bridge running on the port; no IIO client can connect
until it is stopped. Then move SW4 to U2 and press RESET once. Nothing is printed, which is
normal. Read the device with `iio_info` as above; if `/dev/ttyACM0` is not the console (two ports
appear on some boards), use `/dev/ttyACM1`.

### If something fails

| Symptom | Cause and action |
|---|---|
| `error: expected ')' before 'PRIu64'` in `iio_adxl345.c`, `iio_adxl367.c` or `iio_ad7091r.c` | The build used the system compiler. The files already include `<inttypes.h>`, so the compiler's hint is wrong. Put the Arm toolchain first on `PATH` and configure again with `--fresh` |
| `cmake --build` does nothing or repeats an old error | Stale build dir: `cmake --preset <preset> --fresh` |
| `CAPI_DIR not set` | The environment above is missing in this shell |
| Flash: "No such file /dev/ttyACM0" | Board not on USB: check the cable, or try `/dev/ttyACM1` |
| `iio_info` times out or cannot create the context | SW4 still on SE; no RESET after the flash; the flash bridge or another serial reader still holding the port; wrong `ttyACM` number |
| Context opens but has no devices, or only `ad7091r` | Click not seated, socket jumper not on 3-4, or the Click was changed without a RESET |
| `ad7091r` listed with another Click fitted | Expected (no ID register): ignore it |
| Accelerometer not found | Accel Click COMM SEL jumpers mixed; for I2C the address must be 0x1D or 0x53 |
| Garbage or errors on the DK-E8 | An `rtss_he` build was flashed too: `rm -rf build-alif/rtss_he`, reflash |

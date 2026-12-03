# AD717x / AD411x

Driver for the AD717x and AD411x sigma-delta ADCs over SPI (`ad717x.c`), with one register table
per part (`ad411x_regs.h`, `ad7173_8_regs.h`, ...) and an attribute-only IIO device in `iio/`.

## AD4111 on the EVAL-CN0414-ARDZ

The EVAL-CN0414-ARDZ (CN0414) is an Arduino-shaped board that carries an AD4111. Its ID register
reads `0x30Dx`; the AD4111, AD4112, AD4114 and AD7173-8 all read `0x30Dx`, so the ID alone does
not tell them apart. On the CN0414 the part is the AD4111: there is no need to ask which ADC is
fitted, and an app reads the ID to show that the chip answers.

### Wiring

The CN0414 sits on the host board's Arduino header, with its jumpers seated and powered.

| Item | Value |
|---|---|
| Bus | SPI. On the STM32 NUCLEO boards: SPI1, SCK D13, MISO D12, MOSI D11 |
| Chip select | **D10, driven as a GPIO** (PD14 on the STM32 NUCLEO boards: `bsp_ard_d10`). Do not set `.native_cs` on those boards |
| SPI settings | Mode 3 (`CAPI_SPI_MODE_3`, the AD717x needs mode 3), 1 MHz |

### ADC setup used

| Item | Value |
|---|---|
| Reference | Internal 2.5 V (`.ref_en = true`, `INTERNAL_REF`) |
| Coding | Bipolar, 24-bit offset binary (`.bi_unipolar = true`) |
| Input buffer | On (`.input_buff = true`); reference buffer off |
| Output data rate | `sps_1007` |
| Mode | `CONTINUOUS` |
| Channels | VIN0..VIN7 against VINCOM (`VIN0_VINCOM + 0x20 * ch`), 8 channels |
| Optional check channels | Index 8 `REFERENCE` and index 9 `TEMPERATURE_SENSOR` (`num_channels = 10`), each with a known value |

Board details (presets, ports, OpenOCD): `capi-stm32/boards/<board>/README.md`.

### Using it in a CAPI app

Build files: the app goes in `no-OS-click/examples/<app>/`. Add the driver to `CMakeLists.txt`:

```cmake
get_filename_component(DRIVERS "${CMAKE_CURRENT_SOURCE_DIR}/../../drivers" ABSOLUTE)
get_filename_component(UTIL    "${CMAKE_CURRENT_SOURCE_DIR}/../../util"    ABSOLUTE)
set(AD717X "${DRIVERS}/adc/ad717x")
file(GLOB DRV_SRCS CONFIGURE_DEPENDS "${AD717X}/*.c" "${AD717X}/iio/*.c")  # drop iio/*.c for a console-only app
file(GLOB UTIL_SRCS CONFIGURE_DEPENDS "${UTIL}/src/*.c")

capi_create_application(<app> SOURCES src/main.c ${DRV_SRCS} ${UTIL_SRCS})
target_include_directories(<app> PRIVATE "${UTIL}/include" "${AD717X}" "${AD717X}/iio")
```

`project.conf`: `CONFIG_UART=y`, `CONFIG_SPI=y`, `CONFIG_GPIO=y`.

Includes in `src/main.c`: `capi_platform.h capi_uart.h capi_spi.h capi_gpio.h parameters.h` (the
board's BSP: `bsp_uart_cfg`, `bsp_spi_cfg`, `bsp_gpiod_cfg`, `bsp_ard_d10`), `ad717x.h`,
`ad411x_regs.h`, `no_os_util.h`, and for IIO `iiod_uart.h` + `iio_ad717x.h`. For a console app
also `capi_time.h` and `<stdio.h>`. `ad411x_regs.h` defines `ad4111_regs[]`: include it in
**one** `.c` file only.

Bring-up, in this order (each step was needed for it to work):

1. `capi_platform_init();`, then `capi_uart_init(&uart, &bsp_uart_cfg);`.
2. IIO app: no `capi_stdio_init()` and no `printf`. Console app: `capi_stdio_init(uart);` and
   `\r\n` in every `printf`.
3. SPI controller: `capi_spi_init(&spi, &bsp_spi_cfg);`.
4. D10 chip select: `capi_gpio_port_init(&port, &bsp_gpiod_cfg);`, then
   `bsp_ard_d10.port_handle = port;`, and in the SPI device `.cs_gpio = &bsp_ard_d10`,
   `.cs_gpio_num = 1`.

Critical code, IIO app:

```c
static struct iio_ad717x iio;            /* iio and dev must outlive main's locals */
static struct capi_spi_device spi_dev = { .max_speed_hz = 1000000, .mode = CAPI_SPI_MODE_3 };
ad717x_init_param param = {
	.spi_dev = &spi_dev,
	.active_device = ID_AD4111,
	.regs = ad4111_regs,
	.num_regs = NO_OS_ARRAY_SIZE(ad4111_regs),
	.ref_en = true,
	.num_setups = 1,
	.setups[0] = { .bi_unipolar = true, .ref_buff = false, .input_buff = true,
	               .ref_source = INTERNAL_REF },
	.filter_configuration[0].odr = sps_1007,
	.mode = CONTINUOUS,
	.num_channels = 8,            /* 10 adds the two check channels below */
};
```

Channels: VIN0..VIN7 against VINCOM, **not enabled**. `channel_enable = false` matters: the IIO
read enables one channel per conversion; with all enabled the reads come back wrong.

```c
for (ch = 0; ch < 8; ch++)
	param.chan_map[ch] = (struct ad717x_channel_map) {
		.channel_enable = false,
		.analog_inputs.analog_input_pairs =
			(enum ad717x_analog_input_pairs)(VIN0_VINCOM + 0x20 * ch),
	};
/* num_channels = 10:  chan_map[8].analog_inputs.analog_input_pairs = REFERENCE;
 *                     chan_map[9].analog_inputs.analog_input_pairs = TEMPERATURE_SENSOR; */
```

Read the ID first; it shows a missing or unpowered board. Then init and serve:

```c
spi_dev.controller = spi;                   /* cs_gpio = &bsp_ard_d10, cs_gpio_num = 1 */

ad717x_dev probe = {0};                     /* any register table has the ID */
probe.spi_dev = &spi_dev;
probe.regs = ad4111_regs;
probe.num_regs = NO_OS_ARRAY_SIZE(ad4111_regs);
AD717X_Reset(&probe);
capi_wait_us(500);
AD717X_ReadRegister(&probe, AD717X_ID_REG);
/* id = AD717X_GetReg(&probe, AD717X_ID_REG)->value & AD717X_ID_REG_MASK;
 * 0x0000 = no answer (MISO low); an AD411x reads AD411X_ID_REG_VALUE (0x30Dx). */

if (AD717X_Init(&dev, param) == 0)
	iio_ad717x_register(&iio, dev, 2500);   /* 2500 = the 2.5 V reference, in mV */
return iiod_uart_run(uart, NULL);           /* last line, does not return; call it even if
                                               the AD4111 did not answer: the client then
                                               sees 0 devices */
```

If `AD717X_Init()` fails, leave the device out and still serve: an empty context (0 devices) is
how a missing or unpowered CN0414 shows itself.

Critical code, console variant. Same includes and bring-up, with
`capi_stdio_init(uart);` right after `capi_uart_init()`. Print the ID once, then loop.
`ad717x_single_read()` does one conversion and returns the 24-bit code (offset binary); the IIO
driver shifts it right by 8 when the chip appends a status byte, so if codes look 256 times too
large do the same. Print integers, not floats.

```c
printf("AD4111 ID 0x%04X\r\n", id);
while (1) {
	for (ch = 0; ch < 8; ch++) {
		int32_t raw;

		if (ad717x_single_read(dev, ch, &raw)) {
			printf("VIN%u: read failed\r\n", ch);
			continue;
		}
		long mv = (long)(((int64_t)(uint32_t)raw - 8388608) * 2500 / 8388608);
		printf("VIN%u: %ld mV (raw %lu)\r\n", ch, mv, (unsigned long)raw);
	}
	capi_wait_ms(1000);
}
```

Suggested folder names: `ad4111_iio` (IIO app) and `ad4111_console` (console app, banner
`*** ad4111_console: EVAL-CN0414-ARDZ ***`).

### IIO device

| Item | Value |
|---|---|
| Device name | `ad4111` |
| Channels | `voltage0`..`voltage7` (and two more with the check channels). The AD4111's current inputs would be `current<n>` |
| Attributes | `raw`, `scale`, `offset` per channel. `scale` is in mV (0.00298 mV), `offset` is -8388608 |
| Voltage | mV = (raw + offset) x scale = (raw - 8388608) x 2500 / 2^23 |
| Buffer | None: the IIO device is attribute-only. Each `raw` read is a new single conversion; a client can poll but not capture a waveform |

### Expected readings

- `iio_info -u serial:<port>,115200,8n1` prints
  `IIO context has 1 devices:  iio:device0: ad4111  8 channels found` (10 with the check channels),
  each channel with `offset`, `raw` and `scale`.
- With nothing wired to the inputs, every VIN0..VIN7 reads raw near 9.23 million, about 2.5 V
  (mid-scale). That is not a measurement: apply a known voltage to one input and read that
  channel again.

### Known failures

| Symptom | Cause and fix |
|---|---|
| `IIO context has 0 devices` | The AD4111 did not answer. Check the CN0414's jumpers, its power and its seating on the header first (that was the cause the one time it happened), before any code change |
| ID reads `0x0000` | The chip is not answering (MISO low): same checks as above |
| Wrong readings over IIO | `channel_enable` was left true on the VIN channels: the IIO read enables one channel per conversion |
| Console codes 256 times too large | The chip appends a status byte: shift right by 8, as the IIO driver does |
| Does not compile on the NUCLEO-H753ZI | Its BSP has no `ARD_D10_GPIO_PIN` or `bsp_ard_d10`. Add a D10 chip select in the app |

### Streaming

The IIO device above has no buffer. Streaming needs an IIO device with a buffer, written in the
app.

Read first, in `capi/` of the CAPI port of libiio: `README.md`, `include/iio_capi_table.h` (a
device built from a channel table: `read_scan`, `read_scans`, `enable_buffer`, `read_raw`),
`include/iio_capi_part.h`, `include/iio_capi_adc.h`, `include/iiod_uart.h`; and `iio/iio_ad717x.c`
in this folder as the attribute-only reference to copy the channel and attribute handling from.

1. Write an IIO device (a table, `iio_capi_table.h`) for the AD4111 in the app's `main.c` with
   `voltage0..7` as input channels. Signed 32-bit scans are the simplest; keep
   `raw`/`scale`/`offset` working in `read_raw` too.
2. Give it `enable_buffer` (set the AD4111 to continuous conversion on the chosen channels) and
   `read_scan` (read the data register of the next conversion, return one value per channel in
   the mask). In the driver that is `AD717X_ReadRegister(dev, AD717X_DATA_REG)`, or
   `AD717X_WaitForReady()` then read.
3. The sample rate is set by the filter `odr` (`sps_1007` above). With several channels enabled
   the AD4111 scans them in sequence, so the per-channel rate is the ODR divided by the number of
   channels.
4. Receive on the UART should be interrupt driven for streaming (`iiod_uart.h`: polled receive
   can lose bytes). On STM32, check that the platform routes the UART interrupt to
   `capi_uart_isr()` before blaming the client.
5. Test with `iio_rwdev -u serial:<port>,115200,8n1 -b 64 -s 1000 ad4111` or Scopy's ADC plugin.
   Start at a low rate and one channel; raise it only when the stream is clean.

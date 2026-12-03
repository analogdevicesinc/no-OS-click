# ADXL355

no-OS driver for the ADXL355, a 3-axis accelerometer with SPI and I2C interfaces, with an IIO
device in `iio/`. This page also covers the ADXL355 on the EVAL-ADXL355-PMDZ Pmod in a CAPI app.

## Files

| File | What it is |
|---|---|
| `adxl355.c`, `adxl355.h` | the driver; it uses CAPI for SPI, I2C, delay and allocation |
| `iio/iio_adxl355.c`, `iio/iio_adxl355.h` | the IIO device |

## The driver and the CAPI apps

The CAPI console apps talk to the chip's registers directly (the code below), without this
driver, so **use the register code by default for a console app**. Use the driver when asked, and
always for the IIO app ("IIO device" below): `iio/iio_adxl355.c` serves a driver descriptor. Its
`.c` files are then the app's driver sources and this folder its include directory in
`CMakeLists.txt`; follow `adxl355.h`. The driver reads with a full-duplex `capi_spi_transceive()`
(`tx_size == rx_size`), the same transfer as the register code below, not the
`capi_spi_read_command()` that hangs on the Maxim boards.

## EVAL-ADXL355-PMDZ

- 12-pin SPI Pmod (schematic 02_043217 rev B): 1 CS, 2 MOSI, 3 MISO, 4 SCLK, 5/11 GND, 6/12 VCC,
  **7 INT1, 9 INT2, 10 DRDY**, 8 not connected. So no reset pulse is needed.
- SPI **mode 0** (`CAPI_SPI_MODE_0`), 1 MHz, GPIO CS.

### Wiring

On a Maxim FTHR board the Pmod goes in the FTHR-PMD-INTZ hat's SPI socket P6. Through the hat,
INT1 = Feather D13, INT2 = D11, DRDY = D10. The board's README in capi-maxim
(`boards/<board>/README.md`) has the socket, the jumpers and the MCU pin behind each Pmod pin.

## SPI access

The first byte is `(reg << 1) | 1` to read, `(reg << 1)` to write. Reads auto-increment, so one
transfer reads a block. Use a full-duplex `capi_spi_transceive()` with `tx_size == rx_size == n + 1`
and drop reply byte 0 (`capi_spi_read_command()` hangs on the Maxim boards; see the board README,
"SPI with capi-maxim"):

```c
static int adxl_read(struct capi_spi_device *d, uint8_t reg, uint8_t *buf, uint16_t n)
{
	uint8_t tx[16] = { (uint8_t)((reg << 1) | 1) }, rx[16];   /* n <= 15 */
	struct capi_spi_transfer t = { .tx_buf = tx, .rx_buf = rx, .tx_size = n + 1, .rx_size = n + 1 };
	int ret = capi_spi_transceive(d, &t);

	for (uint16_t i = 0; i < n; i++)
		buf[i] = rx[i + 1];
	return ret;
}

static int adxl_write(struct capi_spi_device *d, uint8_t reg, uint8_t val)
{
	uint8_t tx[2] = { (uint8_t)(reg << 1), val };
	struct capi_spi_transfer t = { .tx_buf = tx, .tx_size = 2 };

	return capi_spi_transceive(d, &t);
}
```

## Registers (datasheet)

| Addr | Name | Use |
|---|---|---|
| 0x00, 0x01, 0x02 | DEVID_AD, DEVID_MST, PARTID | read **0xAD, 0x1D, 0xED** |
| 0x04 | STATUS | bit 0 DATA_RDY |
| 0x06, 0x07 | TEMP2, TEMP1 | 12-bit temperature: `((TEMP2 & 0x0F) << 8) \| TEMP1` |
| 0x08..0x10 | XDATA3..ZDATA1 | 3 bytes per axis, X then Y then Z |
| 0x28 | FILTER | bits 3:0 output rate: 0 = 4000 Hz, each step halves it, 10 = 3.906 Hz |
| 0x2C | RANGE | bits 1:0: 1 = ±2 g (reset value), 2 = ±4 g, 3 = ±8 g. Keep bits 7:2 (read, change, write) |
| 0x2D | POWER_CTL | bit 0 STANDBY (1 at reset), bit 1 TEMP_OFF, bit 2 DRDY_OFF. Write 0 to measure |
| 0x2F | RESET | write 0x52 for a soft reset |

Change FILTER and RANGE only in standby (before POWER_CTL = 0).

- Axis value, 20-bit two's complement:
  `v = (d[0] << 12) | (d[1] << 4) | (d[2] >> 4); if (v & 0x80000) v -= 0x100000;`
- Sensitivity: 256000 LSB/g at ±2 g, 128000 at ±4 g, 64000 at ±8 g. `mg = v * 1000 / 256000`
  fits in 32 bits; for m/s² compute mm/s² in `int64_t` (`v * 9807 / 256000`) and cast to `long`.
- Temperature: `T = 25 + (raw - 1885) / -9.05` °C (nominal). Print tenths with integers.

## Required setup in a CAPI app

1. Read 3 bytes from 0x00 and print them **next to the expected values**:
   `IDs: AD=0x%02X (expect AD) MST=0x%02X (expect 1D) PART=0x%02X (expect ED)`. If they do not
   match, stop (keep printing the error).
2. Optional: soft reset (0x2F = 0x52, wait 10 ms), then RANGE and FILTER.
3. POWER_CTL = 0 (measure), then **wait 100 ms**: the first sample after leaving standby is all
   zeros (and the temperature reads 233 °C).
4. In the loop, read 9 bytes from 0x08 (and 2 from 0x06 for the temperature).

## Critical code in a CAPI app's `src/main.c`

Default app: folder `capi-adxl355-demo`, banner `*** capi-adxl355-demo: EVAL-ADXL355-PMDZ ***`,
prints x, y, z (mg) once a second and the ID check. Use `adxl_read()` and `adxl_write()` from
above, with these constants and conversion:

```c
#define REG_DEVID_AD   0x00 /* 0xAD */
#define REG_XDATA3     0x08
#define REG_POWER_CTL  0x2D /* bit 0: 1 = standby, 0 = measure */

static int32_t raw20(const uint8_t *p)   /* 20-bit two's complement */
{
	int32_t v = ((int32_t)p[0] << 12) | ((int32_t)p[1] << 4) | (p[2] >> 4);
	return (v & 0x80000) ? v - 0x100000 : v;
}
```

Locals and setup, after the chip select and the SPI controller are set up (mode 0, 1 MHz, GPIO
CS). Stop on a wrong ID but keep printing:

```c
uint8_t id[3] = {0}, d[9];
struct capi_spi_device spi_dev = {
	.controller = spi, .max_speed_hz = 1000000, .mode = CAPI_SPI_MODE_0,
	.cs_gpio = &cs, .cs_gpio_num = 1,
};

ret = adxl_read(&spi_dev, REG_DEVID_AD, id, 3);
printf("IDs: AD=0x%02X (expect AD) MST=0x%02X (expect 1D) PART=0x%02X (expect ED)\r\n",
       id[0], id[1], id[2]);
if (ret || id[0] != 0xAD || id[1] != 0x1D || id[2] != 0xED) { ret = ret ? ret : -5; goto halt; }
printf("ADXL355 found\r\n");
adxl_write(&spi_dev, REG_POWER_CTL, 0x00);   /* measure */
capi_wait_ms(100);                          /* the first sample after standby is all zeros */
```

Print loop, at the default ±2 g range (256000 LSB/g). Integers only, no floating point:

```c
while (1) {
	ret = adxl_read(&spi_dev, REG_XDATA3, d, 9);          /* uint8_t d[9] */
	if (ret) {
		printf("read failed (%d)\r\n", ret);
	} else {
		int32_t x = raw20(d), y = raw20(d + 3), z = raw20(d + 6);
		printf("raw %ld %ld %ld  -> mg %ld %ld %ld\r\n", (long)x, (long)y, (long)z,
		       (long)(x * 1000 / 256000), (long)(y * 1000 / 256000), (long)(z * 1000 / 256000));
	}
	capi_wait_ms(1000);
}
```

For other apps (tilt, an LED on shake, another range or rate) keep the ID check, the 100 ms wait and
the loop that keeps printing.


## IIO device

`iio/iio_adxl355.h` adds the part to the IIO context of libiio's CAPI port, which a CAPI app serves
to libiio clients (`iio_info`, `iio_attr`, Scopy) over the console UART.

| Item | Value |
|---|---|
| Device name | `adxl355` (`adxl357`, `adxl359` for those parts) |
| Channels | `accel_x`, `accel_y`, `accel_z`: `raw`, `scale` (m/s² per LSB), `offset`; `temp`: `raw`, `scale` (milli °C per LSB), `offset` |
| Value | (raw + offset) × scale |
| Buffer | None: attribute-only. Each `raw` read reads the chip again |

### Required setup in an IIO app

1. The SPI device as in "EVAL-ADXL355-PMDZ" above (mode 0, 1 MHz, GPIO CS from the board's Pmod
   pin file).
2. `adxl355_init()` with `.comm_type = ADXL355_SPI_COMM`, `.dev_type = ID_ADXL355` and
   `.comm_init.spi_dev` set; then `adxl355_set_op_mode(dev, ADXL355_MEAS_TEMP_ON_DRDY_OFF)` and
   **wait 100 ms** (the first sample after standby is all zeros, as in the console app).
3. `iio_adxl355_register()` with a `static struct iio_capi_device`: the descriptor and the struct
   must live as long as the context. It must be measuring when registered.
4. **No `capi_stdio_init()` and no `printf`:** the console UART carries the IIO protocol. The last
   line of `main()` is `return iiod_uart_run(uart, NULL);`.
5. Build: this folder's `*.c` and `iio/*.c` as sources, this folder and `iio/` as include
   directories, and libiio's CAPI port linked (`add_subdirectory("${LIBIIO_DIR}" ...)` and
   `libiio::capi`). It needs a newlib with the 64-bit `PRI*` macros (the Arm GNU toolchain release,
   not Debian's `gcc-arm-none-eabi`).

### Critical code in an IIO app's `src/main.c`

```c
#include "iiod_uart.h"
#include "iio_adxl355.h"

	/* after capi_platform_init(), capi_uart_init(&uart, &bsp_uart_cfg), the SPI controller
	 * and spi_dev as in the console app; no capi_stdio_init() */
	static struct iio_capi_device adxl355_iio;
	struct adxl355_dev *adxl355;
	struct adxl355_init_param ip = {
		.comm_init.spi_dev = &spi_dev,
		.comm_type = ADXL355_SPI_COMM,
		.dev_type = ID_ADXL355,
	};

	ret = adxl355_init(&adxl355, ip);
	if (!ret)
		ret = adxl355_set_op_mode(adxl355, ADXL355_MEAS_TEMP_ON_DRDY_OFF);
	capi_wait_ms(100);
	if (!ret)
		ret = iio_adxl355_register(&adxl355_iio, adxl355);
	/* On an error, still serve the (empty) context: iio_info then shows 0 devices,
	 * which tells the user the part did not answer. */
	return iiod_uart_run(uart, NULL);
```

`spi_dev` must outlive the descriptor: declare it `static` or at the top of `main()`.

### Expected readings

- `iio_info -u serial:<port>,115200,8n1` lists one device, `adxl355`, with 4 channels.
- Board flat: `accel_z` about 9.8 m/s², `accel_x` and `accel_y` near 0; `temp` near room
  temperature (the console app read about 27 °C on the MAX78000FTHR).
- `IIO context has 0 devices`: the part did not answer (or `adxl355_init()` failed): the
  "Troubleshooting" checks below, then the board's Pmod setup.

## App ideas

- Print x, y, z once a second (the default).
- Tilt angle.
- Temperature.
- Light an LED when the board is tilted or shaken.
- A different range (±2/4/8 g) or output rate.

A check a person can see: tilt the board.

## Healthy output (board flat)

```
IDs: AD=0xAD (expect AD) MST=0x1D (expect 1D) PART=0xED (expect ED)
ADXL355 found
```

then one axis near ±1000 mg (9.8 m/s²), the other two near 0, |a| about 1 g, and about 27 °C.
Which axis reads 1 g depends on how the Pmod sits in the socket: that is not an error.

## Troubleshooting

| Symptom | Cause and fix |
|---|---|
| IDs read `0x00`/`0xFF` (constant) | The chip is not answering: Pmod not in P6, or not seated; the hat's P5 not on 3V3; on the MAX78000FTHR a microSD card in the slot |
| Acceleration all zeros, temperature 233 °C | The first sample after standby: wait 100 ms after POWER_CTL = 0 |

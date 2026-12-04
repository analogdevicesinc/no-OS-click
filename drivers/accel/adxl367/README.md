# ADXL367

Driver for the ADXL367 3-axis accelerometer, as carried by the Accel 22 Click.

## Accel 22 Click

| Item | Value |
|---|---|
| Chip | ADXL367 |
| Bus | **SPI only**, 1 MHz, mode 0. Chip select is the socket CS, the controller's SS0 (`native_cs = 0x1`). The chip never answers on I2C |
| Click jumpers | None |
| Board jumper | The board's socket I/O jumper must be on 3.3 V (see the board's README) |
| Units | `adxl367_get_g_xyz()` returns m/s^2 despite its name, as an integer part and a fractional part in units of 10^-9 |
| Start-up | The chip must be put in measure mode, or it reports nothing |

## Using it in a CAPI app

The console readout app `adxl367` reads the acceleration once a second and prints x, y and z. The
build files (`CMakeLists.txt`, `CMakePresets.json`, `module.yml`, `.gitignore`) and the start and
end of `main.c` follow the common Click app layout in
`capi-alif/skills/datax-capi-alif/assets/apps/README.md`. The values for this app:

| Item | Value |
|---|---|
| App folder | `no-OS-click/examples/adxl367` |
| Driver in `NO_OS_CLICK_DRIVERS` | `accel/adxl367` (header `adxl367.h`) |
| Bus header | `capi_spi.h` |
| Project and CMake target | `adxl367_click` |
| `module.yml` description | `CAPI application for the Accel 22 Click (ADXL367) using the no-OS-click driver` |
| Banner | `*** adxl367: Accel 22 Click over SPI ***` |

`project.conf` (comments optional):

```
CONFIG_UART=y
CONFIG_SPI=y
```

Above `main()`, the conversion for printing:

```c
#define ADXL367_CLICK_SPI_CS	0x1       /* the controller's SS0 */

static float adxl367_val_to_float(const struct adxl367_fractional_val *val)
{
	return (float)val->integer + (float)val->fractional / 1000000000.0f;
}
```

Locals at the top of `main()`:

```c
struct capi_spi_controller_handle *spi = NULL;
struct capi_spi_device dev_spi = {
	.max_speed_hz = 1000000,
	.mode = CAPI_SPI_MODE_0,
	.native_cs = ADXL367_CLICK_SPI_CS,
};
struct adxl367_init_param param = {
	.spi_dev = &dev_spi,
	.id = ADXL367_ID,
	.comm_type = ADXL367_SPI_COMM,
};
struct adxl367_dev *adxl367 = NULL;
struct adxl367_fractional_val x, y, z;
```

Init, after the banner. Set the range, then measure mode:

```c
ret = capi_spi_init(&spi, &bsp_spi_cfg);
if (ret) { printf("Click SPI init failed (%d)\r\n", ret); goto halt; }
dev_spi.controller = spi;

ret = adxl367_init(&adxl367, param);
if (!ret)
	ret = adxl367_set_range(adxl367, ADXL367_2G_RANGE);
if (!ret)
	ret = adxl367_set_power_mode(adxl367, ADXL367_OP_MEASURE);
if (ret) { printf("ADXL367 setup failed on the Click SPI (%d)\r\n", ret); goto halt; }
printf("ADXL367 found on the Click SPI\r\n\r\n");
```

Print loop:

```c
while (1) {
	ret = adxl367_get_g_xyz(adxl367, &x, &y, &z);
	if (ret)
		printf("ADXL367: read failed (%d)\r\n", ret);
	else
		printf("ADXL367: x = %6.3f m/s^2, y = %6.3f m/s^2, z = %6.3f m/s^2\r\n",
		       adxl367_val_to_float(&x), adxl367_val_to_float(&y),
		       adxl367_val_to_float(&z));
	capi_wait_ms(1000);
}
```

## Healthy output

With the Click lying flat:

```
ADXL367 found on the Click SPI
ADXL367: x =  0.100 m/s^2, y =  0.100 m/s^2, z =  9.660 m/s^2
```

z is about 9.7 m/s^2, x and y about 0.1.

## Known failures

| Symptom | Cause and fix |
|---|---|
| Setup error `-19` on the Alif DK-B1 | The Click is not seated: some pins are outside the socket holes. Unplug the USB, pull the Click out, check every pin goes into a hole, press it in, replug. No reflash needed |
| Setup error `-19` on the Alif DK-E8 | capi-alif older than `c2f3f20` (the E8 Click CS is not muxed) |
| Setup error `-6` | The app is using I2C. This Click is SPI only: use the SPI code above |

## In the IIO example

`examples/iio` serves it as the IIO device `adxl367`, channels `accel_x`, `accel_y`, `accel_z`
(`raw`, `scale`, `offset`; value = (raw + offset) x scale, and `scale` is m/s^2 per LSB). The
firmware tries I2C at 0x1D and 0x53, then SPI; this Click answers on SPI only.

```bash
iio_attr -u serial:/dev/ttyACM0,115200,8n1 -c adxl367 accel_z raw
```

Flat on the table, `accel_z` is near 9.8 m/s^2 and x and y near 0.

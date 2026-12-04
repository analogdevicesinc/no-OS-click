# AD7091R

Driver for the AD7091R, an SPI ADC with a 2.5 V internal reference, as carried by the ISO ADC 2
Click.

## ISO ADC 2 Click

| Item | Value |
|---|---|
| Chip | AD7091R |
| Bus | **SPI**, 1 MHz, mode 0. Chip select is the socket CS, the controller's SS0 (`native_cs = 0x1`) |
| Extra pin | CONVST is on the socket **RST** pin (`bsp_click_rst`, GPIO port `bsp_click_ctl_port_cfg`) |
| Reference | 2.5 V internal. Volts = code / 4096 x 2.5, done by `ad7091r_convert_to_volts()` |
| ID register | None: init only binds the driver, so it cannot tell whether the Click is fitted |
| Click jumpers | None to set. The board's socket I/O jumper must be on 3.3 V (see the board's README) |

## Using it in a CAPI app

The console readout app `ad7091r` samples the input once a second and prints it. The build files
(`CMakeLists.txt`, `CMakePresets.json`, `module.yml`, `.gitignore`) and the start and end of
`main.c` follow the common Click app layout in `capi-alif/skills/datax-capi-alif/assets/apps/README.md`.
The values for this app:

| Item | Value |
|---|---|
| App folder | `no-OS-click/examples/ad7091r` |
| Driver in `NO_OS_CLICK_DRIVERS` | `adc/ad7091r` (header `ad7091r.h`) |
| Bus headers | `capi_spi.h`, `capi_gpio.h` |
| Project and CMake target | `ad7091r_click` |
| `module.yml` description | `CAPI application for the ISO ADC 2 Click (AD7091R) using the no-OS-click driver` |
| Banner | `*** ad7091r: ISO ADC 2 Click over SPI ***` |

`project.conf` (comments optional). GPIO is needed because CONVST is a GPIO:

```
CONFIG_UART=y
CONFIG_SPI=y
CONFIG_GPIO=y
```

Locals at the top of `main()`:

```c
#define AD7091R_CLICK_SPI_CS	0x1       /* the controller's SS0 */
#define AD7091R_CLICK_VREF	2.5f      /* volts */

struct capi_spi_controller_handle *spi = NULL;
struct capi_gpio_port_handle *ctl_port = NULL;
struct capi_spi_device ad7091r_spi = {
	.max_speed_hz = 1000000,
	.mode = CAPI_SPI_MODE_0,
	.native_cs = AD7091R_CLICK_SPI_CS,
};
struct ad7091r_init_param ad7091r_param = {
	.spi_dev = &ad7091r_spi,
	.convst = &bsp_click_rst,          /* CONVST is on the socket RST pin */
};
struct ad7091r_dev *ad7091r = NULL;
uint16_t code;
```

Init, after the banner. The GPIO port must be set up first and its handle stored in
`bsp_click_rst.port_handle`:

```c
ret = capi_gpio_port_init(&ctl_port, &bsp_click_ctl_port_cfg);
if (ret) { printf("Click RST/INT GPIO port init failed (%d)\r\n", ret); goto halt; }
bsp_click_rst.port_handle = ctl_port;

ret = capi_spi_init(&spi, &bsp_spi_cfg);
if (ret) { printf("Click SPI init failed (%d)\r\n", ret); goto halt; }
ad7091r_spi.controller = spi;

ret = ad7091r_init(&ad7091r, ad7091r_param);
if (ret) { printf("AD7091R init failed (%d)\r\n", ret); goto halt; }
printf("AD7091R on the Click SPI\r\n\r\n");
```

Print loop:

```c
while (1) {
	ret = ad7091r_read_sample(ad7091r, &code);
	if (ret)
		printf("AD7091R: read failed (%d)\r\n", ret);
	else
		printf("AD7091R: v = %6.4f V (code %u)\r\n",
		       ad7091r_convert_to_volts(code, AD7091R_CLICK_VREF), code);
	capi_wait_ms(1000);
}
```

## Healthy output

```
AD7091R on the Click SPI
AD7091R: v = 1.7975 V (code 2945)
```

The value depends on the input; with the input left open it wanders between about 0.7 and 2.0 V.

## In the IIO example

`examples/iio` serves it as the IIO device `ad7091r`, channel `voltage0` (`raw`, `scale`,
`offset`; value = (raw + offset) x scale). The firmware uses SPI with CONVST on the socket RST pin
and the 2.5 V internal reference. Because there is no ID register, `ad7091r` is listed whenever
no accelerometer took the SPI bus, **also with no ISO ADC 2 Click fitted**; its readings mean
something only with that Click in the socket. With another Click fitted, ignore it.

```bash
iio_attr -u serial:/dev/ttyACM0,115200,8n1 -c ad7091r voltage0 raw
```

`voltage0` follows the ADC input.

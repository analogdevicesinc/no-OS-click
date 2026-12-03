# ADT7420

Driver for the ADT7420 I2C temperature sensor. It also drives the ADT7422 on the Surface Temp 2
Click.

## Surface Temp 2 Click

| Item | Value |
|---|---|
| Chip | ADT7422, driven with this driver as `ID_ADT7420` |
| Bus | **I2C**, standard speed |
| Address | 0x48 to 0x4B, set by the Click's jumpers. 0x48 is what answered on the boards tested |
| Resolution | 16-bit, 0.0078 C per step (`resolution_setting = 1`) |
| Board jumper | The board's socket I/O jumper must be on 3.3 V (see the board's README) |

## Using it in a CAPI app

The console readout app `adt7420` reads the temperature once a second and prints it. The build
files (`CMakeLists.txt`, `CMakePresets.json`, `module.yml`, `.gitignore`) and the start and end of
`main.c` follow the common Click app layout in `capi-alif/skills/datax-capi-alif/assets/apps/README.md`.
The values for this app:

| Item | Value |
|---|---|
| App folder | `no-OS-click/examples/adt7420` |
| Driver in `NO_OS_CLICK_DRIVERS` | `temperature/adt7420` (header `adt7420.h`) |
| Bus header | `capi_i2c.h` |
| Project and CMake target | `adt7420_click` |
| `module.yml` description | `CAPI application for the Surface Temp 2 Click (ADT7420) using the no-OS-click driver` |
| Banner | `*** adt7420: Surface Temp 2 Click over I2C ***` |

`project.conf` (comments optional):

```
CONFIG_UART=y
CONFIG_I2C=y
```

The Click's jumpers set the address, so the app tries each one until the driver initializes.
Above `main()`:

```c
static const uint16_t adt7420_click_i2c_addr[] = {
	ADT7420_ADDRESS(0, 0), ADT7420_ADDRESS(0, 1),
	ADT7420_ADDRESS(1, 0), ADT7420_ADDRESS(1, 1),
};
```

Locals at the top of `main()` (plus a loop counter `i`):

```c
struct capi_i2c_controller_handle *i2c = NULL;
struct capi_i2c_device dev_i2c = { .speed = CAPI_I2C_SPEED_STANDARD };
struct adt7420_init_param param = {
	.interface_init.i2c_dev = &dev_i2c,
	.resolution_setting = 1,          /* 16-bit */
	.active_device = ID_ADT7420,
};
struct adt7420_dev *adt7420 = NULL;
```

Init, after the banner:

```c
ret = capi_i2c_init(&i2c, &bsp_i2c_cfg);
if (ret) { printf("Click I2C init failed (%d)\r\n", ret); goto halt; }
dev_i2c.controller = i2c;

for (i = 0; i < sizeof(adt7420_click_i2c_addr) / sizeof(adt7420_click_i2c_addr[0]); i++) {
	dev_i2c.address = adt7420_click_i2c_addr[i];
	ret = adt7420_init(&adt7420, param);
	if (!ret)
		break;
	printf("ADT7420 not found at 0x%02x (%d)\r\n", dev_i2c.address, ret);
	adt7420 = NULL;
}
if (!adt7420)
	goto halt;
printf("ADT7420 found at 0x%02x\r\n\r\n", dev_i2c.address);
```

Print loop:

```c
while (1) {
	printf("ADT7420: t = %7.3f C\r\n", adt7420_get_temperature(adt7420));
	capi_wait_ms(1000);
}
```

## Healthy output

At room temperature:

```
ADT7420 found at 0x48
ADT7420: t = 24.531 C
```

The first line may be preceded by `not found` lines for addresses that did not answer.

## Known failures

| Symptom | Cause and fix |
|---|---|
| I2C error `-6` at every address | The Click is not seated, or the board's socket jumper is not on 3-4 (3.3 V) |
| I2C probe `-1` or `-5` on the Alif DK-B1 | capi-alif older than `780042d` (no repeated START on the B1) |

## In the IIO example

`examples/iio` serves it as the IIO device `adt7420`, channel `temp` (`raw`, `scale`, `offset`;
value = (raw + offset) x scale). The firmware tries I2C address **0x48 only**, unlike the console
app.

```bash
iio_attr -u serial:/dev/ttyACM0,115200,8n1 -c adt7420 temp raw
```

The value should be near the room's temperature.

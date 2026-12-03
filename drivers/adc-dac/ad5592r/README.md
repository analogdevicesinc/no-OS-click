# AD5592R / AD5593R

no-OS driver for the AD5592R, an 8-channel ADC, DAC and GPIO with an SPI interface, and the
AD5593R, its I2C version. This page covers the AD5592R on the EVAL-AD5592R-PMDZ Pmod in a CAPI
app.

## Files

| File | Part |
|---|---|
| `ad5592r.c`, `ad5592r.h` | AD5592R (SPI) |
| `ad5592r-base.c`, `ad5592r-base.h` | shared by both parts |
| `ad5593r.c`, `ad5593r.h` | AD5593R (I2C) |

An AD5592R app builds **only `ad5592r.c` and `ad5592r-base.c`**. In a CAPI app's
`CMakeLists.txt`, with `NO_OS_CLICK_DIR` pointing at this repo:

```cmake
set(AD5592R_DIR "${NO_OS_CLICK_DIR}/drivers/adc-dac/ad5592r")
# sources:      "${AD5592R_DIR}/ad5592r.c" "${AD5592R_DIR}/ad5592r-base.c"
# include dir:  "${AD5592R_DIR}"
```

## EVAL-AD5592R-PMDZ

- 12-pin SPI Pmod: 1 CS, 2 MOSI, 3 MISO, 4 SCLK, 5/11 GND, 6/12 3.3 V, 7 IO16, **8 RESET (active
  low)**, 9 RDY, 10 IO12. Green LED DS1 shows power. JP1 (VREF) as shipped works with the internal
  2.5 V reference.
- Terminal blocks: **P3** has CH3, CH2, CH1, CH0, GND, VDD; **P2** has VREF, GND, CH7, CH6, CH5,
  CH4. Each channel CH0..CH7 can be an ADC input, a DAC output, both, or a GPIO.
- Use the **0 to VREF** range (0 to 2.5 V) for the ADC and the DAC. The 0 to 2×VREF range cannot
  go above the chip's 3.3 V supply here.
- There is no ID register.

### Wiring

On a Maxim FTHR board the Pmod goes in the FTHR-PMD-INTZ hat's SPI socket P6; the board's README
in capi-maxim (`boards/<board>/README.md`) has the socket, the jumpers and the MCU pin behind each
Pmod pin, including RESET (pin 8). For an app that reads a voltage, add this line to the setup:

> Your wire into the right terminal: P3 has CH3..CH0, GND, VDD and P2 has VREF, GND,
> CH7..CH4. Keep inputs between 0 V and 2.5 V.

## Required setup in a CAPI app

1. **Pulse RESET** (Pmod pin 8: low, 1 ms, high, wait 10 ms) **before** anything else on the SPI
   bus. Without it the chip stays in reset and every read is 0.
2. SPI **mode 1** (`CAPI_SPI_MODE_1`), 1 MHz, GPIO CS. The datasheet, no-OS and Linux use mode 2,
   which does not work on the Maxim boards (capi-maxim with a GPIO chip select; see the board
   README, "SPI with capi-maxim"); mode 1 samples on the same edge. Say why in a comment in
   `main.c`.
3. Init:

   ```c
   struct ad5592r_init_param param = {
   	.int_ref = true,
   	.spi_dev = &spi_dev,
   	.adc_range = ZERO_TO_VREF,
   	.dac_range = ZERO_TO_VREF,
   	/* .channel_modes[n] = CH_MODE_ADC / CH_MODE_DAC / CH_MODE_DAC_AND_ADC /
   	 *                     CH_MODE_GPI / CH_MODE_GPO; unlisted channels stay CH_MODE_UNUSED */
   };
   struct ad5592r_dev *dev = NULL;
   ret = ad5592r_init(&dev, &param);
   ```

4. **Prove the chip answers.** `ad5592r_init()` returns 0 even when nothing is connected (it only
   writes, and its own check compares zeros). Read `AD5592R_REG_ADC_EN` with `ad5592r_reg_read()`
   and keep it (init set it from the channel modes), write `0x5A`, read it back, compare the low
   byte, print `ADC_EN write 0x5A, readback 0x%04X  <-- AD5592R answers` (or `(no answer)`), then
   write the kept value back. Do **not** use the PULLDOWN register for this: the chip reports a
   pull-down on every unused pin, so it reads `0xFF` whatever was written.

Wrong read-backs and what they mean:

| Read-back | Meaning |
|---|---|
| `0x0000` | SPI mode 2 or 3: the chip is not listening |
| constant `0x00FF` or `0x007F` | mode 1 or 0 without the reset pulse: the chip is not listening |
| `0x2D` for `0x5A` | mode 0, one bit late |

## Reading and writing (from the driver)

- `ad5592r_read_adc(dev, chan, &v)`: one conversion. The result carries its channel in bits
  15:12 and the code in bits 11:0. Check `(v >> 12) == chan`, then `code = v & 0x0FFF`.
  mV = code × 2500 / 4096. The channel must be in `CH_MODE_ADC` or `CH_MODE_DAC_AND_ADC`.
- `ad5592r_multi_read_adc(dev, mask, values)`: one conversion of each channel in `mask`, results
  in channel order, each with its channel in bits 15:12.
- `ad5592r_write_dac(dev, chan, code)`: 12-bit code, code = mV × 4096 / 2500, at most 4095. The
  channel must be in `CH_MODE_DAC` or `CH_MODE_DAC_AND_ADC`.
- `CH_MODE_DAC_AND_ADC` on one channel reads back its own DAC output, with no wire: a quick DAC
  check. A DAC on one channel wired to an ADC on another is a check a person can see.
- GPIO: `ad5592r_gpio_set(dev, chan, value)`, `ad5592r_gpio_get(dev, chan)` (returns the level),
  on channels in `CH_MODE_GPO` / `CH_MODE_GPI`.

## Temperature

`ad5592r_read_adc(dev, AD5592R_TEMPERATURE_CHANNEL, &v)` (channel 8; the driver waits the track
time). With the 0 to VREF range and VREF = 2.5 V:

```c
/* datasheet, Temperature Indicator */
T_celsius = 25 + (code - 819) / 2.654
```

Healthy: codes 826..832, about 27..30 °C at room temperature.

**MAX32655FTHR: about 1 in 10 single conversions is wrong.** Codes near 463..466 or
841..849 instead of about 829, with the channel bits still 8. SPI is clean (0 errors in 4000
read-back cycles), and the track wait, SPI speed, ADC buffer, gap between conversions and the
state of the unused Pmod pins made no difference. The cause is not known. Take the **median of 9**
conversions per printed value, and say in a code comment and in the report that this hides a
known, unexplained error. On the MAX78000FTHR about 30 single readings were all 830..832, too few
to say it has none: use the median there too. Treat ADC readings on the I/O pins the same way
until they are shown to be clean.

## Critical code in a CAPI app's `src/main.c`

Default app: folder `capi-ad5592r-voltages`, banner `*** capi-ad5592r-voltages: EVAL-AD5592R-PMDZ ***`.
Once a second it prints the chip temperature and the voltage on all eight I/O channels: CH0 is
`CH_MODE_DAC_AND_ADC`, its DAC stepping 500, 1000, 1500, 2000 mV and its ADC reading the pin back
(a check with no wire); CH1..CH7 are `CH_MODE_ADC`. Every value is a median of 9 conversions (see
the MAX32655FTHR note above). The channel modes go in the init parameters:

```c
	.channel_modes = {
		CH_MODE_DAC_AND_ADC,	/* CH0: DAC, read back by the ADC */
		CH_MODE_ADC, CH_MODE_ADC, CH_MODE_ADC, CH_MODE_ADC,
		CH_MODE_ADC, CH_MODE_ADC, CH_MODE_ADC,
	},
```

The read-back check then reads `ADC_EN` first (init set it to `0xFF` from these modes), writes
`0x5A`, compares, and writes the kept value back. In the loop: `ad5592r_write_dac(dev, 0, mV *
4096 / 2500)`, wait 5 ms, then the median of 9 for the temperature (channel 8) and for each
channel 0..7, mV = (code × 2500 + 2048) / 4096. Print one line per second, for example
`#3 temp 29.1 C | CH0 DAC 2000 mV, read 2000 mV (ok) | CH1 15 CH2 16 ... CH7 20 mV`, with `ok`
when the read-back is within 25 mV of the DAC setting.

The temperature conversion and the median (a temperature-only app uses just these):

```c
static float ad5592r_code_to_celsius(uint16_t code)
{
	return 25.0f + ((float)code - 819.0f) / 2.654f;     /* 0 to VREF range, VREF 2.5 V */
}

#define TEMP_SAMPLES 9
static int read_temp_code(struct ad5592r_dev *dev, uint16_t *median)
{
	uint16_t c[TEMP_SAMPLES], v;
	int ret;

	for (int i = 0; i < TEMP_SAMPLES; i++) {
		ret = ad5592r_read_adc(dev, AD5592R_TEMPERATURE_CHANNEL, &v);
		if (ret)
			return ret;
		if ((v >> 12) != AD5592R_TEMPERATURE_CHANNEL)   /* channel number in bits 15:12 */
			return -EIO;
		v &= 0xFFF;
		int j = i;                                       /* insertion sort */
		while (j > 0 && c[j - 1] > v) { c[j] = c[j - 1]; j--; }
		c[j] = v;
	}
	*median = c[TEMP_SAMPLES / 2];
	return 0;
}
```

Add `#include "ad5592r.h"` and `#include <errno.h>` (for `-EIO`). Setup, after the banner. The
order is: reset pulse, chip select, SPI controller, then the driver (mode 1, 1 MHz, GPIO CS, all
channels unused). `board_pmod_reset_pulse()`, `board_pmod_cs_get()` and `board_pmod_spi_cfg` are
the app's per-board Pmod pin file (see the board README in capi-maxim):

```c
struct ad5592r_dev *dev = NULL;
uint16_t readback = 0, code = 0;

ret = board_pmod_reset_pulse();
printf("Pmod RESET pulse: %d\r\n", ret);
if (!ret)
	ret = board_pmod_cs_get(&cs);
if (!ret)
	ret = capi_spi_init(&spi, &board_pmod_spi_cfg);
if (ret)
	goto halt;

struct capi_spi_device spi_dev = {
	.controller = spi,
	.max_speed_hz = 1000000,
	.mode = CAPI_SPI_MODE_1,          /* why not mode 2: see "Required setup" */
	.cs_gpio = &cs,
	.cs_gpio_num = 1,
};
struct ad5592r_init_param param = {   /* channel_modes left unused: only the temperature is read */
	.int_ref = true, .spi_dev = &spi_dev, .adc_range = ZERO_TO_VREF, .dac_range = ZERO_TO_VREF,
};

ret = ad5592r_init(&dev, &param);
printf("ad5592r_init: %d\r\n", ret);
if (ret)
	goto halt;

/* the chip has no ID register: prove it answers by writing a register and reading it back */
ret = ad5592r_reg_write(dev, AD5592R_REG_ADC_EN, 0x5A);
if (!ret)
	ret = ad5592r_reg_read(dev, AD5592R_REG_ADC_EN, &readback);
if (!ret && (readback & 0xFF) != 0x5A)
	ret = -EIO;
printf("ADC_EN write 0x5A, readback 0x%04X%s\r\n", readback,
       ret ? "  (no answer: check wiring and SPI mode)" : "  <-- AD5592R answers");
if (!ret)
	ret = ad5592r_reg_write(dev, AD5592R_REG_ADC_EN, 0);   /* all pins unused again */
if (ret)
	goto halt;
```

Print loop. `printf` has no float support here, so print tenths by hand, with the sign printed
separately:

```c
while (1) {
	ret = read_temp_code(dev, &code);
	if (ret) {
		printf("temperature read failed (%d)\r\n", ret);
	} else {
		float t = ad5592r_code_to_celsius(code);
		int t10 = (int)(t * 10.0f + (t < 0 ? -0.5f : 0.5f));
		int a10 = t10 < 0 ? -t10 : t10;

		printf("temp code %u -> %s%d.%d C\r\n", code, t10 < 0 ? "-" : "", a10 / 10, a10 % 10);
	}
	capi_wait_ms(1000);
}
```

For other apps (a DAC driving a wire, GPIO) keep the reset pulse, the mode, the read-back check,
the medians and the loop that keeps printing.

## App ideas

- Print the temperature and the voltages on the eight I/O pins, with CH0's DAC read back (the
  default, run on the MAX78000FTHR).
- Print the chip temperature only.
- Set a DAC output to a voltage.
- Drive a pin from a DAC and read it back on another, through a wire.
- Use an I/O pin as a digital input or output.

A check a person can see: wire P2's **VREF** terminal to one channel (it reads about 2500 mV), or
**GND** (about 0 mV). Do not wire 3.3 V in: the ADC range is 0 to 2.5 V.

## Healthy output

```
*** <app>: EVAL-AD5592R-PMDZ ***

ADC_EN write 0x5A, readback 0x005A  <-- AD5592R answers
ADC_EN 0xFF (CH0..CH7 are ADC inputs); CH0 is also the DAC

#0 temp 29.1 C | CH0 DAC 500 mV, read 500 mV (ok) | CH1 14 CH2 13 CH3 14 CH4 16 CH5 15 CH6 13 CH7 13 mV
#1 temp 29.5 C | CH0 DAC 1000 mV, read 1000 mV (ok) | CH1 16 CH2 16 CH3 18 CH4 16 CH5 20 CH6 20 CH7 15 mV
```

(MAX78000FTHR, nothing wired to the terminals.) Unwired inputs read about 10..25 mV:
that is not a measurement. A temperature-only app prints `temp code 829 -> 28.8 C`.

## Troubleshooting

| Symptom | Cause and fix |
|---|---|
| Read-back `0x0000`, `0x00FF` or `0x007F` | Chip in reset or not selected: the app did not pulse RESET (Pmod pin 8), or used SPI mode 0, 2 or 3. Use mode 1 and the reset pulse above |
| Temperature jumps now and then (MAX32655FTHR) | The known 1-in-10 wrong conversion: take the median of 9 |

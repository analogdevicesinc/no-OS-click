# ADXL345

Driver for the ADXL345 3-axis accelerometer, as carried by the Accel Click.

## Accel Click

| Item | Value |
|---|---|
| Chip | ADXL345 |
| Bus | I2C or SPI, chosen by the Click's **COMM SEL** jumpers. All of them must be on the same side |
| I2C address | 0x1D or 0x53 |
| Board jumper | The board's socket I/O jumper must be on 3.3 V (see the board's README) |

There is no console readout app for this Click. It is used through the IIO example.

## In the IIO example

`examples/iio` serves it as the IIO device `adxl345`, channels `accel_x`, `accel_y`, `accel_z`
(`raw`, `scale`, `offset`; value = (raw + offset) x scale). The firmware tries I2C at 0x1D and
0x53, then SPI, so either COMM SEL setting works.

```bash
iio_attr -u serial:/dev/ttyACM0,115200,8n1 -c adxl345 accel_z raw
```

Flat on the table, `accel_z` is near 9.8 m/s^2 and x and y near 0.

## Known failures

| Symptom | Cause and fix |
|---|---|
| Accelerometer not found | COMM SEL jumpers mixed: put them all on the same side. For I2C the address must be 0x1D or 0x53 |

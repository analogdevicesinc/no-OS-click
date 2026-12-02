/***************************************************************************//**
 *   @file   iio_adxl355.h
 *   @brief  IIO support of the ADXL355 driver.
********************************************************************************
 * Copyright 2026(c) Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
*******************************************************************************/
#ifndef IIO_ADXL355_H_
#define IIO_ADXL355_H_

#include "iio_device.h"
#include "adxl355.h"

/*
 * An ADXL355, ADXL357 or ADXL359 served to libiio clients through libiio's
 * CAPI port, as the IIO device "adxl355", "adxl357" or "adxl359". It has
 * four channels: accel_x, accel_y and accel_z, each with raw, scale
 * (m/s^2) and offset, and temp, with raw, scale (milli degrees Celsius)
 * and offset.
 */

/* Add the part to the IIO context. dev must be measuring; iio is filled
 * here and, like dev, kept for as long as the context exists. Call before
 * the context is created (iiod_<transport>_run()). Returns 0 or a negative
 * error code. */
int iio_adxl355_register(struct iio_capi_device *iio,
			 struct adxl355_dev *dev);

#endif /* IIO_ADXL355_H_ */

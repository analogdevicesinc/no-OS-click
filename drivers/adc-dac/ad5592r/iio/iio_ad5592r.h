/***************************************************************************//**
 *   @file   iio_ad5592r.h
 *   @brief  IIO support of the AD5592R and AD5593R driver.
********************************************************************************
 * Copyright 2026(c) Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
*******************************************************************************/
#ifndef IIO_AD5592R_H_
#define IIO_AD5592R_H_

#include "iio_device.h"
#include "ad5592r-base.h"

/*
 * An AD5592R (SPI) or AD5593R (I2C) served to libiio clients through
 * libiio's CAPI port, as the IIO device "ad5592r" or "ad5593r". Each I/O
 * pin set as ADC is an input channel voltage<n>, each one set as DAC an
 * output channel voltage<n>, and one set as both has the two. Each has raw
 * and scale (millivolts). temp, the temperature indicator, has raw, scale
 * (milli degrees Celsius) and offset. The GPIO pins are not served.
 */

/* Add the part to the IIO context. dev must be initialized; iio is filled
 * here and, like dev, kept for as long as the context exists. Call before
 * the context is created (iiod_<transport>_run()). Returns 0 or a negative
 * error code. */
int iio_ad5592r_register(struct iio_capi_device *iio, struct ad5592r_dev *dev);

#endif /* IIO_AD5592R_H_ */

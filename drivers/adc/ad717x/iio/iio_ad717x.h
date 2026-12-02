/***************************************************************************//**
 *   @file   iio_ad717x.h
 *   @brief  IIO support of the AD717x driver.
********************************************************************************
 * Copyright 2026(c) Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
*******************************************************************************/
#ifndef IIO_AD717X_H_
#define IIO_AD717X_H_

#include "iio_device.h"
#include "ad717x.h"

/*
 * An AD717x or AD411x served to libiio clients through libiio's CAPI port,
 * as the IIO device named after the part ("ad4111", "ad7173-8", ...).
 * It has one channel for each channel of the driver: voltage<n>, or
 * current<n> for the current inputs of the AD4111 and AD4112. Each has raw,
 * scale (millivolts or milliamps) and offset; each raw read is a new single
 * conversion.
 */
struct iio_ad717x {
	struct iio_capi_device iio;
	ad717x_dev *dev;
	/* The reference, in millivolts, of the setups that use the external
	 * reference or AVDD. The internal one is 2500. */
	uint32_t vref_mv;
};

/* Add the AD717x to the IIO context. iio is filled here and, like dev,
 * kept for as long as the context exists. Call before the context is
 * created (iiod_<transport>_run()). Returns 0 or a negative error code. */
int iio_ad717x_register(struct iio_ad717x *iio, ad717x_dev *dev,
			uint32_t vref_mv);

#endif /* IIO_AD717X_H_ */

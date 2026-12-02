/***************************************************************************//**
 *   @file   iio_adxl355.c
 *   @brief  IIO support of the ADXL355 driver.
********************************************************************************
 * Copyright 2026(c) Analog Devices, Inc.
 *
 * SPDX-License-Identifier: BSD-3-Clause
*******************************************************************************/
#include <errno.h>
#include <inttypes.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "no_os_util.h"
#include "iio_adxl355.h"

#define IIO_ADXL355_NB_AXES		3
#define IIO_ADXL355_TEMP		IIO_ADXL355_NB_AXES
#define IIO_ADXL355_NB_CHANNELS		(IIO_ADXL355_NB_AXES + 1)

static const char *const iio_adxl355_channels[IIO_ADXL355_NB_CHANNELS] = {
	"accel_x", "accel_y", "accel_z", "temp"
};

static const char *const iio_adxl355_attrs[] = {"raw", "scale", "offset"};

/**
 * @brief Add the three axes and the temperature, each with raw, scale and
 *        offset.
 */
static int iio_adxl355_add_channels(const struct iio_capi_device *iio,
				    struct iio_device *iio_device)
{
	const struct iio_data_format fmt = {0};
	struct iio_channel *chn;
	unsigned int i, j;
	int ret;

	(void)iio;

	for (i = 0; i < IIO_ADXL355_NB_CHANNELS; i++) {
		/* Returns NULL, not an error pointer, when it fails. */
		chn = iio_device_add_channel(iio_device, i,
					     iio_adxl355_channels[i],
					     NULL, NULL, false, false, &fmt);
		if (!chn)
			return -ENOMEM;

		/* The channel, one more, so that none is 0. */
		iio_channel_set_pdata(chn,
				      (struct iio_channel_pdata *)(uintptr_t)(i + 1));

		for (j = 0; j < NO_OS_ARRAY_SIZE(iio_adxl355_attrs); j++) {
			ret = iio_channel_add_attr(chn, iio_adxl355_attrs[j],
						   IIO_ATTR_TYPE_CHANNEL, NULL);
			if (ret)
				return ret;
		}
	}

	return 0;
}

/**
 * @brief Read an axis' raw, a 20-bit two's complement value.
 */
static int iio_adxl355_read_axis(struct adxl355_dev *dev, uintptr_t axis,
				 int32_t *val)
{
	uint32_t xyz[IIO_ADXL355_NB_AXES];

	if (adxl355_get_raw_xyz(dev, &xyz[0], &xyz[1], &xyz[2]))
		return -EIO;

	/* Sign-extend from bit 19. */
	*val = (int32_t)(xyz[axis] << 12) >> 12;

	return 0;
}

/**
 * @brief Read a channel's raw, scale or offset.
 * @return The length of the value, its NUL included, or a negative error
 *         code.
 */
static int iio_adxl355_read_attr(const struct iio_capi_device *iio,
				 const struct iio_device *iio_device,
				 const struct iio_attr *attr, char *dst, size_t len)
{
	struct adxl355_dev *dev = iio->handle;
	const char *name = iio_attr_get_name(attr);
	bool adxl355 = dev->dev_type == ID_ADXL355;
	uint64_t scale;
	uint16_t temp;
	uintptr_t ch;
	int32_t val;
	int ret;

	(void)iio_device;

	if (attr->type != IIO_ATTR_TYPE_CHANNEL)
		return -ENOENT;

	ch = (uintptr_t)iio_channel_get_pdata(attr->iio.chn) - 1;
	if (ch >= IIO_ADXL355_NB_CHANNELS)
		return -EINVAL;

	if (ch == IIO_ADXL355_TEMP) {
		if (!strcmp(name, "raw")) {
			if (adxl355_get_raw_temp(dev, &temp))
				return -EIO;
			ret = snprintf(dst, len, "%u", temp);
		} else if (!strcmp(name, "scale")) {
			/* -110.497238 milli degrees Celsius per LSB. */
			ret = snprintf(dst, len, "-%" PRId32 ".%06" PRId32,
				       -ADXL355_TEMP_SCALE_FACTOR /
				       ADXL355_TEMP_SCALE_FACTOR_DIV,
				       -ADXL355_TEMP_SCALE_FACTOR %
				       ADXL355_TEMP_SCALE_FACTOR_DIV);
		} else if (!strcmp(name, "offset")) {
			/* The intercept: -2111.25 LSB, -2078.25 on the
			 * ADXL359. */
			val = adxl355 || dev->dev_type == ID_ADXL357 ?
			      ADXL355_TEMP_OFFSET : ADXL359_TEMP_OFFSET;
			ret = snprintf(dst, len, "-%" PRId32 ".%02" PRId32,
				       -val / ADXL355_TEMP_OFFSET_DIV,
				       -val % ADXL355_TEMP_OFFSET_DIV);
		} else {
			return -ENOENT;
		}
	} else if (!strcmp(name, "raw")) {
		if (iio_adxl355_read_axis(dev, ch, &val))
			return -EIO;
		ret = snprintf(dst, len, "%" PRId32, val);
	} else if (!strcmp(name, "scale")) {
		/* Billionths of m/s^2 at the lowest range, twice that for
		 * each range above. */
		scale = adxl355 ? ADXL355_ACC_SCALE_FACTOR_MUL :
			ADXL359_ACC_SCALE_FACTOR_MUL;
		scale <<= dev->range - 1;
		ret = snprintf(dst, len, "0.%09" PRIu64, scale);
	} else if (!strcmp(name, "offset")) {
		/* raw is in two's complement, 0 at 0 g. */
		ret = snprintf(dst, len, "0");
	} else {
		return -ENOENT;
	}

	if (ret < 0 || (size_t)ret >= len)
		return -ERANGE;

	return ret + 1;
}

static const struct iio_capi_device_api iio_adxl355_api = {
	.add_channels = iio_adxl355_add_channels,
	.read_attr = iio_adxl355_read_attr,
};

int iio_adxl355_register(struct iio_capi_device *iio,
			 struct adxl355_dev *dev)
{
	static const char *const names[] = {
		[ID_ADXL355] = "adxl355",
		[ID_ADXL357] = "adxl357",
		[ID_ADXL359] = "adxl359",
	};

	if (!iio || !dev || dev->dev_type >= NO_OS_ARRAY_SIZE(names))
		return -EINVAL;

	*iio = (struct iio_capi_device) {
		.name = names[dev->dev_type],
		.handle = dev,
		.api = &iio_adxl355_api,
	};

	return iio_capi_device_register(iio);
}

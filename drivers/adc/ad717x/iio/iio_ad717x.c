/***************************************************************************//**
 *   @file   iio_ad717x.c
 *   @brief  IIO support of the AD717x driver.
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
#include "iio_ad717x.h"

/* The internal reference, in millivolts */
#define IIO_AD717X_INT_VREF_MV		2500
/* The VINx inputs of the AD411x have a 10:1 divider. */
#define IIO_AD717X_VIN_DIVIDER		10
/* The current inputs of the AD4111 and AD4112 have a 50 ohm shunt. */
#define IIO_AD717X_SHUNT_OHM		50

static const char *const iio_ad717x_names[] = {
	[ID_AD4111] = "ad4111",
	[ID_AD4112] = "ad4112",
	[ID_AD4113] = "ad4113",
	[ID_AD4114] = "ad4114",
	[ID_AD4115] = "ad4115",
	[ID_AD4116] = "ad4116",
	[ID_AD7172_2] = "ad7172-2",
	[ID_AD7172_4] = "ad7172-4",
	[ID_AD7173_8] = "ad7173-8",
	[ID_AD7175_2] = "ad7175-2",
	[ID_AD7175_8] = "ad7175-8",
	[ID_AD7176_2] = "ad7176-2",
	[ID_AD7177_2] = "ad7177-2",
};

static const char *const iio_ad717x_attrs[] = {"raw", "scale", "offset"};

/* The AD411x select a channel's inputs by pair, the AD717x by input. */
static bool iio_ad717x_is_ad411x(const ad717x_dev *dev)
{
	return dev->active_device <= ID_AD4116;
}

static bool iio_ad717x_is_current(const ad717x_dev *dev, uint8_t ch)
{
	if (dev->active_device != ID_AD4111 && dev->active_device != ID_AD4112)
		return false;

	switch (dev->chan_map[ch].analog_inputs.analog_input_pairs) {
	case IIN0P_IIN0M:
	case IIN1P_IIN1M:
	case IIN2P_IIN2M:
	case IIN3P_IIN3M:
		return true;
	default:
		return false;
	}
}

/* The VINx pairs go through the divider, the ADCINx, temperature and
 * reference ones do not. */
static bool iio_ad717x_has_divider(const ad717x_dev *dev, uint8_t ch)
{
	enum ad717x_analog_input_pairs pair;

	if (!iio_ad717x_is_ad411x(dev) || iio_ad717x_is_current(dev, ch))
		return false;

	pair = dev->chan_map[ch].analog_inputs.analog_input_pairs;
	switch (pair) {
	case ADCIN11_ADCIN12:
	case ADCIN12_ADCIN11:
	case ADCIN13_ADCIN14:
	case ADCIN14_ADCIN13:
	case ADCIN11_ADCIN15:
	case ADCIN12_ADCIN15:
	case ADCIN13_ADCIN15:
	case ADCIN14_ADCIN15:
	case TEMPERATURE_SENSOR:
	case REFERENCE:
		return false;
	default:
		return true;
	}
}

/* The data register bits, without the status byte. */
static uint8_t iio_ad717x_resolution(ad717x_dev *dev)
{
	ad717x_st_reg *ifmode = AD717X_GetReg(dev, AD717X_IFMODE_REG);
	uint8_t bits;

	if (dev->active_device == ID_AD4113)
		bits = 16;
	else if (dev->active_device == ID_AD7177_2)
		bits = 32;
	else
		bits = 24;

	if (ifmode && (ifmode->value & AD717X_IFMODE_REG_DATA_WL16) &&
	    bits == 24)
		bits = 16;

	return bits;
}

static bool iio_ad717x_has_status(ad717x_dev *dev)
{
	ad717x_st_reg *ifmode = AD717X_GetReg(dev, AD717X_IFMODE_REG);

	return ifmode && (ifmode->value & AD717X_IFMODE_REG_DATA_STAT);
}

/**
 * @brief Add a channel for each channel of the driver, with raw, scale and
 *        offset.
 */
static int iio_ad717x_add_channels(const struct iio_capi_device *iio,
				   struct iio_device *iio_device)
{
	const struct iio_ad717x *adc = (const struct iio_ad717x *)iio;
	const struct iio_data_format fmt = {0};
	struct iio_channel *chn;
	char id[16];
	uint8_t ch;
	size_t i;
	int ret;

	for (ch = 0; ch < adc->dev->num_channels; ch++) {
		snprintf(id, sizeof(id), "%s%u",
			 iio_ad717x_is_current(adc->dev, ch) ? "current" : "voltage",
			 ch);

		/* Returns NULL, not an error pointer, when it fails. */
		chn = iio_device_add_channel(iio_device, ch, id, NULL, NULL,
					     false, false, &fmt);
		if (!chn)
			return -ENOMEM;

		/* The channel, one more, so that none is 0. */
		iio_channel_set_pdata(chn,
				      (struct iio_channel_pdata *)(uintptr_t)(ch + 1));

		for (i = 0; i < NO_OS_ARRAY_SIZE(iio_ad717x_attrs); i++) {
			ret = iio_channel_add_attr(chn, iio_ad717x_attrs[i],
						   IIO_ATTR_TYPE_CHANNEL, NULL);
			if (ret)
				return ret;
		}
	}

	return 0;
}

/**
 * @brief Read a channel's raw, a new conversion, scale or offset.
 * @return The length of the value, its NUL included, or a negative error
 *         code.
 */
static int iio_ad717x_read_attr(const struct iio_capi_device *iio,
				const struct iio_device *iio_device,
				const struct iio_attr *attr, char *dst, size_t len)
{
	const struct iio_ad717x *adc = (const struct iio_ad717x *)iio;
	ad717x_dev *dev = adc->dev;
	const char *name = iio_attr_get_name(attr);
	struct ad717x_channel_setup *setup;
	uint64_t scale;
	uint32_t vref_mv;
	uintptr_t ch;
	int32_t code;
	uint8_t bits;
	int ret;

	(void)iio_device;

	if (attr->type != IIO_ATTR_TYPE_CHANNEL)
		return -ENOENT;

	ch = (uintptr_t)iio_channel_get_pdata(attr->iio.chn) - 1;
	if (ch >= dev->num_channels)
		return -EINVAL;

	setup = &dev->setups[dev->chan_map[ch].setup_sel];
	bits = iio_ad717x_resolution(dev);

	if (!strcmp(name, "raw")) {
		if (ad717x_single_read(dev, ch, &code))
			return -EIO;
		/* The status byte follows the data. */
		if (iio_ad717x_has_status(dev))
			code = (int32_t)((uint32_t)code >> 8);
		ret = snprintf(dst, len, "%" PRIu32, (uint32_t)code);
	} else if (!strcmp(name, "scale")) {
		vref_mv = (setup->ref_source == INTERNAL_REF) ?
			  IIO_AD717X_INT_VREF_MV : adc->vref_mv;
		/* vref_mv / 2^bits, or 2^(bits - 1) when bipolar, in nano. */
		scale = (uint64_t)vref_mv * 1000000000ULL;
		if (iio_ad717x_is_current(dev, ch))
			scale /= IIO_AD717X_SHUNT_OHM;
		else if (iio_ad717x_has_divider(dev, ch))
			scale *= IIO_AD717X_VIN_DIVIDER;
		bits -= setup->bi_unipolar ? 1 : 0;
		scale = (scale + (1ULL << (bits - 1))) >> bits;
		ret = snprintf(dst, len, "%" PRIu64 ".%09" PRIu64,
			       scale / 1000000000, scale % 1000000000);
	} else if (!strcmp(name, "offset")) {
		/* Offset binary when bipolar: 0 V at 2^(bits - 1). */
		if (setup->bi_unipolar)
			ret = snprintf(dst, len, "-%" PRIu32,
				       (uint32_t)1 << (bits - 1));
		else
			ret = snprintf(dst, len, "0");
	} else {
		return -ENOENT;
	}

	if (ret < 0 || (size_t)ret >= len)
		return -ERANGE;

	return ret + 1;
}

static const struct iio_capi_device_api iio_ad717x_api = {
	.add_channels = iio_ad717x_add_channels,
	.read_attr = iio_ad717x_read_attr,
};

int iio_ad717x_register(struct iio_ad717x *iio, ad717x_dev *dev,
			uint32_t vref_mv)
{
	if (!iio || !dev ||
	    (uint32_t)dev->active_device >= NO_OS_ARRAY_SIZE(iio_ad717x_names))
		return -EINVAL;

	*iio = (struct iio_ad717x) {
		.iio = {
			.name = iio_ad717x_names[dev->active_device],
			.handle = dev,
			.api = &iio_ad717x_api,
		},
		.dev = dev,
		.vref_mv = vref_mv,
	};

	return iio_capi_device_register(&iio->iio);
}

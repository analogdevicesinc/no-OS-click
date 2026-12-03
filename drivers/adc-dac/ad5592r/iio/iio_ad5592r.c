/***************************************************************************//**
 *   @file   iio_ad5592r.c
 *   @brief  IIO support of the AD5592R and AD5593R driver.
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
#include <stdlib.h>
#include <string.h>
#include "no_os_util.h"
#include "iio_ad5592r.h"

#define IIO_AD5592R_BITS		12
#define IIO_AD5592R_CODE_MSK		0x0FFF

/* The channel number in the channel's pdata, one more so that none is 0,
 * and whether it is the output one. */
#define IIO_AD5592R_PDATA_OUTPUT	NO_OS_BIT(8)

/*
 * The temperature indicator (datasheet, Temperature Indicator), with the
 * ADC range of m times VREF: 6.635 / (m * VREF) LSB per degree Celsius,
 * and -1881.625 / (m * VREF) LSB at 0 degrees Celsius, VREF in volts.
 */
#define IIO_AD5592R_TEMP_GAIN		6635ULL	/* 1/1000 LSB/C at 1 V */
#define IIO_AD5592R_TEMP_OFFSET		1881625ULL /* 1/1000 LSB at 1 V */

static bool iio_ad5592r_is_adc(uint8_t mode)
{
	return mode == CH_MODE_ADC || mode == CH_MODE_DAC_AND_ADC;
}

static bool iio_ad5592r_is_dac(uint8_t mode)
{
	return mode == CH_MODE_DAC || mode == CH_MODE_DAC_AND_ADC;
}

static int iio_ad5592r_add_channel(struct iio_device *iio_device, long index,
				   const char *id, bool output,
				   uintptr_t pdata, bool offset)
{
	static const char *const attrs[] = {"raw", "scale", "offset"};
	const struct iio_data_format fmt = {0};
	struct iio_channel *chn;
	size_t i;
	int ret;

	/* Returns NULL, not an error pointer, when it fails. */
	chn = iio_device_add_channel(iio_device, index, id, NULL, NULL,
				     output, false, &fmt);
	if (!chn)
		return -ENOMEM;

	iio_channel_set_pdata(chn, (struct iio_channel_pdata *)pdata);

	for (i = 0; i < NO_OS_ARRAY_SIZE(attrs) - (offset ? 0 : 1); i++) {
		ret = iio_channel_add_attr(chn, attrs[i], IIO_ATTR_TYPE_CHANNEL,
					   NULL);
		if (ret)
			return ret;
	}

	return 0;
}

/**
 * @brief Add a channel for each ADC and DAC pin, and temp.
 */
static int iio_ad5592r_add_channels(const struct iio_capi_device *iio,
				    struct iio_device *iio_device)
{
	struct ad5592r_dev *dev = iio->handle;
	char id[16];
	uint8_t ch;
	int ret;

	for (ch = 0; ch < dev->num_channels; ch++) {
		snprintf(id, sizeof(id), "voltage%u", ch);

		if (iio_ad5592r_is_adc(dev->channel_modes[ch])) {
			ret = iio_ad5592r_add_channel(iio_device, ch, id, false,
						      ch + 1, false);
			if (ret)
				return ret;
		}

		if (iio_ad5592r_is_dac(dev->channel_modes[ch])) {
			ret = iio_ad5592r_add_channel(iio_device, ch, id, true,
						      (ch + 1) |
						      IIO_AD5592R_PDATA_OUTPUT,
						      false);
			if (ret)
				return ret;
		}
	}

	return iio_ad5592r_add_channel(iio_device, AD5592R_TEMPERATURE_CHANNEL,
				       "temp", false,
				       AD5592R_TEMPERATURE_CHANNEL + 1, true);
}

/* The channel of an attribute, and whether it is the output one. */
static int iio_ad5592r_attr_channel(const struct ad5592r_dev *dev,
				    const struct iio_attr *attr, uint8_t *ch,
				    bool *output)
{
	uintptr_t pdata;

	if (attr->type != IIO_ATTR_TYPE_CHANNEL)
		return -ENOENT;

	pdata = (uintptr_t)iio_channel_get_pdata(attr->iio.chn);
	*output = pdata & IIO_AD5592R_PDATA_OUTPUT;
	pdata &= ~IIO_AD5592R_PDATA_OUTPUT;
	if (!pdata || pdata - 1 > AD5592R_TEMPERATURE_CHANNEL ||
	    (pdata - 1 != AD5592R_TEMPERATURE_CHANNEL &&
	     pdata - 1 >= dev->num_channels))
		return -EINVAL;

	*ch = pdata - 1;

	return 0;
}

/**
 * @brief Read a channel's raw, a new conversion or the last DAC code,
 *        scale or offset.
 * @return The length of the value, its NUL included, or a negative error
 *         code.
 */
static int iio_ad5592r_read_attr(const struct iio_capi_device *iio,
				 const struct iio_device *iio_device,
				 const struct iio_attr *attr, char *dst,
				 size_t len)
{
	struct ad5592r_dev *dev = iio->handle;
	const char *name = iio_attr_get_name(attr);
	enum ad559xr_range range;
	uint32_t vref_mv;
	uint64_t val;
	uint16_t code;
	bool output;
	uint8_t ch;
	int ret;

	(void)iio_device;

	ret = iio_ad5592r_attr_channel(dev, attr, &ch, &output);
	if (ret)
		return ret;

	ret = ad5592r_get_ref(dev, &vref_mv);
	if (ret)
		return ret;
	range = output ? dev->dac_range : dev->adc_range;
	/* m, of the m times VREF range */
	val = range == ZERO_TO_2VREF ? 2 : 1;

	if (!strcmp(name, "raw")) {
		if (output) {
			code = dev->cached_dac[ch];
		} else {
			if (dev->ops->read_adc(dev, ch, &code))
				return -EIO;
			code &= IIO_AD5592R_CODE_MSK;
		}
		ret = snprintf(dst, len, "%u", code);
	} else if (!strcmp(name, "scale")) {
		if (ch == AD5592R_TEMPERATURE_CHANNEL)
			/* Billionths of milli degrees Celsius per LSB. */
			val = val * vref_mv * 1000000000000ULL /
			      IIO_AD5592R_TEMP_GAIN;
		else
			/* Billionths of millivolts per LSB. */
			val = (val * vref_mv * 1000000000ULL) >>
			      IIO_AD5592R_BITS;
		ret = snprintf(dst, len, "%" PRIu64 ".%09" PRIu64,
			       val / 1000000000, val % 1000000000);
	} else if (!strcmp(name, "offset") &&
		   ch == AD5592R_TEMPERATURE_CHANNEL) {
		/* Thousandths of LSB. */
		val = IIO_AD5592R_TEMP_OFFSET * 1000 / (val * vref_mv);
		ret = snprintf(dst, len, "-%" PRIu64 ".%03" PRIu64,
			       val / 1000, val % 1000);
	} else {
		return -ENOENT;
	}

	if (ret < 0 || (size_t)ret >= len)
		return -ERANGE;

	return ret + 1;
}

/**
 * @brief Write a DAC channel's raw, a code from 0 to 4095.
 * @return The length written, or a negative error code.
 */
static int iio_ad5592r_write_attr(const struct iio_capi_device *iio,
				  const struct iio_device *iio_device,
				  const struct iio_attr *attr, const char *src,
				  size_t len)
{
	struct ad5592r_dev *dev = iio->handle;
	unsigned long code;
	bool output;
	char *end;
	uint8_t ch;
	int ret;

	(void)iio_device;

	ret = iio_ad5592r_attr_channel(dev, attr, &ch, &output);
	if (ret)
		return ret;

	if (strcmp(iio_attr_get_name(attr), "raw"))
		return -ENOENT;
	if (!output)
		return -EPERM;

	code = strtoul(src, &end, 0);
	if (end == src || code > IIO_AD5592R_CODE_MSK)
		return -EINVAL;

	if (dev->ops->write_dac(dev, ch, (uint16_t)code))
		return -EIO;

	return (int)len;
}

static int iio_ad5592r_reg_read(const struct iio_capi_device *iio,
				uint32_t reg, uint32_t *val)
{
	struct ad5592r_dev *dev = iio->handle;
	uint16_t v;

	if (reg > AD5592R_REG_RESET)
		return -EINVAL;
	if (dev->ops->reg_read(dev, reg, &v))
		return -EIO;

	*val = v;

	return 0;
}

static int iio_ad5592r_reg_write(const struct iio_capi_device *iio,
				 uint32_t reg, uint32_t val)
{
	struct ad5592r_dev *dev = iio->handle;

	if (reg > AD5592R_REG_RESET || val > 0x7FF)
		return -EINVAL;

	return dev->ops->reg_write(dev, reg, val) ? -EIO : 0;
}

static const struct iio_capi_device_api iio_ad5592r_api = {
	.add_channels = iio_ad5592r_add_channels,
	.read_attr = iio_ad5592r_read_attr,
	.write_attr = iio_ad5592r_write_attr,
	.reg_read = iio_ad5592r_reg_read,
	.reg_write = iio_ad5592r_reg_write,
};

int iio_ad5592r_register(struct iio_capi_device *iio, struct ad5592r_dev *dev)
{
	if (!iio || !dev || !dev->ops)
		return -EINVAL;

	*iio = (struct iio_capi_device) {
		/* The AD5592R is the SPI part, the AD5593R the I2C one. */
		.name = dev->spi ? "ad5592r" : "ad5593r",
		.handle = dev,
		.api = &iio_ad5592r_api,
	};

	return iio_capi_device_register(iio);
}

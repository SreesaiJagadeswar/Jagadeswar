// SPDX-License-Identifier: GPL-2.0
#define pr_fmt(fmt) "bitscore: " fmt

#include <linux/module.h>
#include <linux/mutex.h>

#include "bitscore.h"
#include "bitscore_priv.h"

int bitscore_sample_count(void)
{
	int c;

	mutex_lock(&bitscore_lock);
	c = bitscore_count;
	mutex_unlock(&bitscore_lock);

	return c;
}
EXPORT_SYMBOL_GPL(bitscore_sample_count);

int bitscore_sample_avg(void)
{
	int i, sum = 0, c;

	mutex_lock(&bitscore_lock);
	c = bitscore_count;
	for (i = 0; i < c; i++)
		sum += bitscore_samples[i];
	mutex_unlock(&bitscore_lock);

	return c ? sum / c : 0;
}
EXPORT_SYMBOL_GPL(bitscore_sample_avg);

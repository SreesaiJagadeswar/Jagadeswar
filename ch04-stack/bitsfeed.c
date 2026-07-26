// SPDX-License-Identifier: GPL-2.0
#define pr_fmt(fmt) "bitsfeed: " fmt

#include <linux/module.h>
#include <linux/init.h>
#include <linux/jiffies.h>
#include <linux/moduleparam.h>
#include <linux/minmax.h>

#include "bitscore.h"

static int nsamples = 5;
module_param(nsamples, int, 0444);
MODULE_PARM_DESC(nsamples, "Number of samples to feed (1-50, default 5)");

static int __init bitsfeed_init(void)
{
	int i;

	if (nsamples < 1 || nsamples > 50) {
		pr_warn_ratelimited("nsamples=%d out of range, clamping\n",
				    nsamples);
		nsamples = clamp(nsamples, 1, 50);
	}

	for (i = 0; i < nsamples; i++)
		bitscore_add_sample((int)(jiffies_to_msecs(jiffies) % 100));

	pr_info("fed %d samples: count=%d avg=%d\n",
		nsamples, bitscore_sample_count(), bitscore_sample_avg());

	return 0;
}

static void __exit bitsfeed_exit(void)
{
	pr_info("unloaded\n");
}

module_init(bitsfeed_init);
module_exit(bitsfeed_exit);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Your Name <your-bits-id>");
MODULE_DESCRIPTION("bitsfeed: feeds samples into bitscore");

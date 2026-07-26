// SPDX-License-Identifier: GPL-2.0
#define pr_fmt(fmt) "bitscore: " fmt

#include <linux/module.h>
#include <linux/init.h>
#include <linux/mutex.h>
#include <linux/string.h>

#include "bitscore.h"
#include "bitscore_priv.h"

int bitscore_samples[BITSCORE_MAX_SAMPLES];
int bitscore_count;
DEFINE_MUTEX(bitscore_lock);

void bitscore_add_sample(int value)
{
	mutex_lock(&bitscore_lock);
	if (bitscore_count < BITSCORE_MAX_SAMPLES) {
		bitscore_samples[bitscore_count++] = value;
	} else {
		memmove(bitscore_samples, bitscore_samples + 1,
			(BITSCORE_MAX_SAMPLES - 1) * sizeof(int));
		bitscore_samples[BITSCORE_MAX_SAMPLES - 1] = value;
	}
	mutex_unlock(&bitscore_lock);
}
EXPORT_SYMBOL_GPL(bitscore_add_sample);

static int __init bitscore_init(void)
{
	pr_info("loaded\n");
	return 0;
}

static void __exit bitscore_exit(void)
{
	pr_info("unloaded\n");
}

module_init(bitscore_init);
module_exit(bitscore_exit);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Your Name <your-bits-id>");
MODULE_DESCRIPTION("bitscore: in-kernel sample store core");

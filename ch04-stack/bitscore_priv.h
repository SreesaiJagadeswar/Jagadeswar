#ifndef _BITSCORE_PRIV_H
#define _BITSCORE_PRIV_H

#include <linux/mutex.h>

#define BITSCORE_MAX_SAMPLES 64

extern int bitscore_samples[BITSCORE_MAX_SAMPLES];
extern int bitscore_count;
extern struct mutex bitscore_lock;

#endif


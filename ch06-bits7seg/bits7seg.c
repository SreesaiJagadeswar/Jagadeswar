// SPDX-License-Identifier: GPL-2.0
#define pr_fmt(fmt) "bits7seg: " fmt

#include <linux/module.h>
#include <linux/init.h>
#include <linux/fs.h>
#include <linux/cdev.h>
#include <linux/device.h>
#include <linux/uaccess.h>
#include <linux/slab.h>
#include <linux/mutex.h>
#include <linux/bitops.h>
#include <linux/kstrtox.h>

#define BITS7SEG_NMINORS 4
#define BITS7SEG_NAME    "bits7seg"

/* Register offsets within the emulated register block */
#define REG_DIGIT  0
#define REG_CTRL   1
#define REG_STATUS 2
#define REG_COUNT  3

/* REG_CTRL bits */
#define CTRL_EN    BIT(0)
#define CTRL_BLANK BIT(1)

/* REG_STATUS bits */
#define STATUS_READY BIT(0)

struct seg_dev {
	struct cdev cdev;
	struct device *dev;
	u8 *regs;
	struct mutex lock;
	int minor;
};

static dev_t bits7seg_devt;
static struct class *bits7seg_class;
static struct seg_dev *seg_devs[BITS7SEG_NMINORS];

/* ---------- sysfs attribute: digit ---------- */

static ssize_t digit_show(struct device *dev, struct device_attribute *attr,
			   char *buf)
{
	struct seg_dev *sd = dev_get_drvdata(dev);
	u8 val;

	mutex_lock(&sd->lock);
	val = sd->regs[REG_DIGIT];
	mutex_unlock(&sd->lock);

	return sysfs_emit(buf, "%u\n", val);
}

static ssize_t digit_store(struct device *dev, struct device_attribute *attr,
			    const char *buf, size_t count)
{
	struct seg_dev *sd = dev_get_drvdata(dev);
	u8 val;
	int ret;

	ret = kstrtou8(buf, 10, &val);
	if (ret)
		return ret;

	if (val > 9)
		return -EINVAL;

	mutex_lock(&sd->lock);
	sd->regs[REG_DIGIT] = val;
	mutex_unlock(&sd->lock);

	return count;
}

static DEVICE_ATTR_RW(digit);

/* ---------- file_operations ---------- */

static int bits7seg_open(struct inode *inode, struct file *filp)
{
	struct seg_dev *sd = container_of(inode->i_cdev, struct seg_dev, cdev);

	filp->private_data = sd;
	return 0;
}

static int bits7seg_release(struct inode *inode, struct file *filp)
{
	filp->private_data = NULL;
	return 0;
}

static ssize_t bits7seg_read(struct file *filp, char __user *ubuf,
			      size_t count, loff_t *ppos)
{
	struct seg_dev *sd = filp->private_data;
	char kbuf[64];
	int len;
	u8 digit, ctrl;

	mutex_lock(&sd->lock);
	digit = sd->regs[REG_DIGIT];
	ctrl = sd->regs[REG_CTRL];
	mutex_unlock(&sd->lock);

	len = scnprintf(kbuf, sizeof(kbuf), "digit=%u en=%u blank=%u\n",
			 digit,
			 !!(ctrl & CTRL_EN),
			 !!(ctrl & CTRL_BLANK));

	return simple_read_from_buffer(ubuf, count, ppos, kbuf, len);
}

static ssize_t bits7seg_write(struct file *filp, const char __user *ubuf,
			       size_t count, loff_t *ppos)
{
	struct seg_dev *sd = filp->private_data;
	char c;

	if (count < 1)
		return -EINVAL;

	if (copy_from_user(&c, ubuf, 1))
		return -EFAULT;

	if (c < '0' || c > '9')
		return -EINVAL;

	mutex_lock(&sd->lock);
	sd->regs[REG_DIGIT] = c - '0';
	sd->regs[REG_CTRL] |= CTRL_EN;
	mutex_unlock(&sd->lock);

	return count;
}

static const struct file_operations bits7seg_fops = {
	.owner   = THIS_MODULE,
	.open    = bits7seg_open,
	.release = bits7seg_release,
	.read    = bits7seg_read,
	.write   = bits7seg_write,
};

/* ---------- per-device setup / teardown ---------- */

static void bits7seg_free_one(struct seg_dev *sd)
{
	if (!sd)
		return;

	if (sd->dev)
		device_destroy(bits7seg_class, MKDEV(MAJOR(bits7seg_devt), sd->minor));

	cdev_del(&sd->cdev);
	kfree(sd->regs);
	mutex_destroy(&sd->lock);
	kfree(sd);
}

static int bits7seg_init_one(int minor)
{
	struct seg_dev *sd;
	dev_t devt = MKDEV(MAJOR(bits7seg_devt), minor);
	int ret;

	sd = kzalloc(sizeof(*sd), GFP_KERNEL);
	if (!sd)
		return -ENOMEM;

	sd->minor = minor;
	mutex_init(&sd->lock);

	sd->regs = kzalloc(REG_COUNT, GFP_KERNEL);
	if (!sd->regs) {
		ret = -ENOMEM;
		goto err_free_sd;
	}

	sd->regs[REG_STATUS] = STATUS_READY;

	cdev_init(&sd->cdev, &bits7seg_fops);
	sd->cdev.owner = THIS_MODULE;

	ret = cdev_add(&sd->cdev, devt, 1);
	if (ret)
		goto err_free_regs;

	sd->dev = device_create(bits7seg_class, NULL, devt, sd,
				 "%s%d", BITS7SEG_NAME, minor);
	if (IS_ERR(sd->dev)) {
		ret = PTR_ERR(sd->dev);
		sd->dev = NULL;
		goto err_cdev_del;
	}

	ret = device_create_file(sd->dev, &dev_attr_digit);
	if (ret)
		goto err_device_destroy;

	seg_devs[minor] = sd;
	return 0;

err_device_destroy:
	device_destroy(bits7seg_class, devt);
	sd->dev = NULL;
err_cdev_del:
	cdev_del(&sd->cdev);
err_free_regs:
	kfree(sd->regs);
err_free_sd:
	mutex_destroy(&sd->lock);
	kfree(sd);
	return ret;
}

/* ---------- module init / exit ---------- */

static int __init bits7seg_init(void)
{
	int ret, i, created = 0;

	ret = alloc_chrdev_region(&bits7seg_devt, 0, BITS7SEG_NMINORS,
				   BITS7SEG_NAME);
	if (ret)
		return ret;

	bits7seg_class = class_create(BITS7SEG_NAME);
	if (IS_ERR(bits7seg_class)) {
		ret = PTR_ERR(bits7seg_class);
		goto err_unregister;
	}

	for (i = 0; i < BITS7SEG_NMINORS; i++) {
		ret = bits7seg_init_one(i);
		if (ret)
			goto err_teardown;
		created++;
	}

	pr_info("loaded: major=%d minors=%d\n", MAJOR(bits7seg_devt),
		BITS7SEG_NMINORS);
	return 0;

err_teardown:
	for (i = 0; i < created; i++) {
		bits7seg_free_one(seg_devs[i]);
		seg_devs[i] = NULL;
	}
	class_destroy(bits7seg_class);
err_unregister:
	unregister_chrdev_region(bits7seg_devt, BITS7SEG_NMINORS);
	return ret;
}

static void __exit bits7seg_exit(void)
{
	int i;

	for (i = BITS7SEG_NMINORS - 1; i >= 0; i--) {
		bits7seg_free_one(seg_devs[i]);
		seg_devs[i] = NULL;
	}

	class_destroy(bits7seg_class);
	unregister_chrdev_region(bits7seg_devt, BITS7SEG_NMINORS);

	pr_info("unloaded\n");
}

module_init(bits7seg_init);
module_exit(bits7seg_exit);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Your Name <2025CA01068>");
MODULE_DESCRIPTION("bits7seg: emulated multi-minor seven-segment char driver");

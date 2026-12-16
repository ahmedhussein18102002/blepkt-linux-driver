// SPDX-License-Identifier: GPL-2.0-or-later
#include <linux/module.h>
#include <linux/platform_device.h>
#include <linux/of.h>
#include <linux/miscdevice.h>
#include <linux/fs.h>
#include <linux/io.h>
#include <linux/idr.h>
#include <linux/kref.h>
#include <linux/mutex.h>
#include <linux/slab.h>
#include "reg_model.h"

struct blepkt_dev {
	struct miscdevice misc;
	struct kref refs;
	struct mutex lock;
	bool dead;
	bool simulated;
	void __iomem *base;
	struct bp_regs regs;
	int instance;
	char name[32];
};

static DEFINE_IDA(instances);
static struct platform_device *sim_pdev;
static bool sim;
module_param(sim, bool, 0444);
MODULE_PARM_DESC(sim, "Create a software-only platform device");

static u32 bp_read(struct blepkt_dev *d, u32 offset)
{
	if (d->simulated)
		return bp_regs_read(&d->regs, offset);
	return readl(d->base + offset);
}

static void bp_free(struct kref *ref)
{
	struct blepkt_dev *d = container_of(ref, struct blepkt_dev, refs);

	kfree(d);
}

static int bp_open(struct inode *inode, struct file *file)
{
	struct miscdevice *misc = file->private_data;
	struct blepkt_dev *d = container_of(misc, struct blepkt_dev, misc);

	/* misc core serializes this callback against misc_deregister(). */
	kref_get(&d->refs);
	file->private_data = d;
	return 0;
}

static int bp_release(struct inode *inode, struct file *file)
{
	struct blepkt_dev *d = file->private_data;

	kref_put(&d->refs, bp_free);
	return 0;
}

static const struct file_operations bp_fops = {
	.owner = THIS_MODULE,
	.open = bp_open,
	.release = bp_release,
	.llseek = no_llseek,
};

static int bp_probe(struct platform_device *pdev)
{
	struct blepkt_dev *d;
	struct resource *res;
	int ret;

	d = kzalloc(sizeof(*d), GFP_KERNEL);
	if (!d)
		return -ENOMEM;
	kref_init(&d->refs);
	mutex_init(&d->lock);
	d->simulated = pdev == sim_pdev;
	if (d->simulated) {
		bp_regs_reset(&d->regs);
	} else {
		res = platform_get_resource(pdev, IORESOURCE_MEM, 0);
		if (!res || resource_size(res) < BP_SIZE) {
			ret = -EINVAL;
			goto fail;
		}
		d->base = devm_ioremap_resource(&pdev->dev, res);
		if (IS_ERR(d->base)) {
			ret = PTR_ERR(d->base);
			goto fail;
		}
	}
	if (bp_read(d, BP_ID) != BP_ID_VALUE) {
		ret = -ENODEV;
		goto fail;
	}
	d->instance = ida_alloc(&instances, GFP_KERNEL);
	if (d->instance < 0) {
		ret = d->instance;
		goto fail;
	}
	snprintf(d->name, sizeof(d->name), "blepkt%d", d->instance);
	d->misc.minor = MISC_DYNAMIC_MINOR;
	d->misc.name = d->name;
	d->misc.fops = &bp_fops;
	d->misc.parent = &pdev->dev;
	d->misc.mode = 0600;
	ret = misc_register(&d->misc);
	if (ret)
		goto fail_id;
	platform_set_drvdata(pdev, d);
	dev_info(&pdev->dev, "%s: %s backend\n", d->name,
		 d->simulated ? "simulation" : "MMIO");
	return 0;

fail_id:
	ida_free(&instances, d->instance);
fail:
	kref_put(&d->refs, bp_free);
	return ret;
}

static void bp_remove(struct platform_device *pdev)
{
	struct blepkt_dev *d = platform_get_drvdata(pdev);

	misc_deregister(&d->misc);
	mutex_lock(&d->lock);
	d->dead = true;
	mutex_unlock(&d->lock);
	ida_free(&instances, d->instance);
	kref_put(&d->refs, bp_free);
}

static const struct of_device_id bp_of_match[] = {
	{ .compatible = "example,blepkt-v1" },
	{ }
};
MODULE_DEVICE_TABLE(of, bp_of_match);

static struct platform_driver bp_driver = {
	.probe = bp_probe,
	.remove = bp_remove,
	.driver = {
		.name = "blepkt",
		.of_match_table = bp_of_match,
	},
};

static int __init bp_init(void)
{
	int ret = platform_driver_register(&bp_driver);

	if (ret || !sim)
		return ret;
	sim_pdev = platform_device_alloc("blepkt", PLATFORM_DEVID_NONE);
	if (!sim_pdev) {
		ret = -ENOMEM;
		goto fail_driver;
	}
	ret = platform_device_add(sim_pdev);
	if (ret) {
		platform_device_put(sim_pdev);
		sim_pdev = NULL;
		goto fail_driver;
	}
	/* platform_device_add can succeed even if the bound driver's probe fails. */
	if (!platform_get_drvdata(sim_pdev)) {
		platform_device_unregister(sim_pdev);
		sim_pdev = NULL;
		ret = -ENODEV;
		goto fail_driver;
	}
	return 0;
fail_driver:
	platform_driver_unregister(&bp_driver);
	return ret;
}

static void __exit bp_exit(void)
{
	if (sim_pdev)
		platform_device_unregister(sim_pdev);
	platform_driver_unregister(&bp_driver);
	ida_destroy(&instances);
}
module_init(bp_init);
module_exit(bp_exit);
MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("Teaching BLE packet accelerator platform driver");

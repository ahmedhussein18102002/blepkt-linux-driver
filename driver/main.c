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
#include <linux/string.h>
#include <linux/interrupt.h>
#include <linux/completion.h>
#include <linux/workqueue.h>
#include <linux/spinlock.h>
#include <linux/uaccess.h>
#include <linux/compat.h>
#include "blepkt_uapi.h"
#include "reg_model.h"

struct blepkt_dev {
	struct miscdevice misc;
	struct kref refs;
	struct mutex lock;
	bool dead;
	bool simulated;
	void __iomem *base;
	struct bp_regs regs;
	spinlock_t sim_lock;
	struct delayed_work work;
	struct completion done;
	int irq;
	int instance;
	char name[32];
};

static DEFINE_IDA(instances);
static struct platform_device *sim_pdev;
static bool sim;
static unsigned int sim_delay_ms = 5;
module_param(sim_delay_ms, uint, 0644);
MODULE_PARM_DESC(sim_delay_ms, "Simulation latency; >500 injects a timeout");
module_param(sim, bool, 0444);
MODULE_PARM_DESC(sim, "Create a software-only platform device");

static u32 bp_read(struct blepkt_dev *d, u32 offset)
{
	unsigned long flags;
	u32 value;

	if (!d->simulated)
		return readl(d->base + offset);
	spin_lock_irqsave(&d->sim_lock, flags);
	value = bp_regs_read(&d->regs, offset);
	spin_unlock_irqrestore(&d->sim_lock, flags);
	return value;
}

static void bp_write(struct blepkt_dev *d, u32 offset, u32 value)
{
	unsigned long flags;
	int start;

	if (!d->simulated) {
		writel(value, d->base + offset);
		return;
	}
	spin_lock_irqsave(&d->sim_lock, flags);
	start = bp_regs_write(&d->regs, offset, value);
	spin_unlock_irqrestore(&d->sim_lock, flags);
	if (start)
		schedule_delayed_work(&d->work,
				      msecs_to_jiffies(READ_ONCE(sim_delay_ms)));
}

/* No mutex or user copy in IRQ context; acknowledge the level before wakeup. */
static irqreturn_t bp_irq(int irq, void *data)
{
	struct blepkt_dev *d = data;

	if (!(bp_read(d, BP_IRQ_STATUS) & BP_IRQ))
		return IRQ_NONE;
	bp_write(d, BP_IRQ_STATUS, BP_IRQ);
	(void)bp_read(d, BP_ID);
	complete(&d->done);
	return IRQ_HANDLED;
}

static void bp_work(struct work_struct *work)
{
	struct blepkt_dev *d = container_of(to_delayed_work(work),
						    struct blepkt_dev, work);
	unsigned long flags;
	bool pending;

	spin_lock_irqsave(&d->sim_lock, flags);
	bp_regs_finish(&d->regs);
	pending = bp_regs_irq(&d->regs);
	spin_unlock_irqrestore(&d->sim_lock, flags);
	if (pending)
		bp_irq(0, d);
}

/* Called with transaction mutex held (or before publication).
 * Drain both producer and IRQ before the next reinit_completion.
 */
static void bp_quiesce(struct blepkt_dev *d)
{
	if (d->simulated)
		cancel_delayed_work_sync(&d->work);
	bp_write(d, BP_IRQ_ENABLE, 0);
	bp_write(d, BP_CONTROL, BP_RESET);
	(void)bp_read(d, BP_ID);
	if (!d->simulated && d->irq >= 0)
		synchronize_irq(d->irq);
}

static long bp_ioctl(struct file *file, unsigned int cmd, unsigned long arg)
{
	struct blepkt_dev *d = file->private_data;
	struct blepkt_job job;
	void __user *up = (void __user *)arg;
	u32 i, j, word, status;
	long ret;

	if (cmd != BLEPKT_IOC_RUN)
		return -ENOTTY;
	if (copy_from_user(&job, up, sizeof(job)))
		return -EFAULT;
	if (job.reserved || job.channel > 39 || job.crc_init > 0xffffff ||
	    job.mode > BP_DECODE ||
	    (job.mode == BP_ENCODE && job.input_len > BP_MAX_PDU) ||
	    (job.mode == BP_DECODE &&
	     (job.input_len < 3 || job.input_len > BP_MAX_FRAME)))
		return -EINVAL;
	memset(job.output, 0, sizeof(job.output));
	job.output_len = job.crc = job.error = 0;
	ret = mutex_lock_interruptible(&d->lock);
	if (ret)
		return ret;
	if (d->dead) {
		ret = -ENODEV;
		goto unlock;
	}
	bp_quiesce(d);
	reinit_completion(&d->done);
	bp_write(d, BP_MODE, job.mode);
	bp_write(d, BP_CHANNEL, job.channel);
	bp_write(d, BP_SEED, job.crc_init);
	bp_write(d, BP_LEN, job.input_len);
	for (i = 0; i < job.input_len; i += 4) {
		word = 0;
		for (j = 0; j < 4 && i + j < job.input_len; j++)
			word |= (u32)job.input[i + j] << (8 * j);
		bp_write(d, BP_INPUT + i, word);
	}
	bp_write(d, BP_IRQ_ENABLE, BP_IRQ);
	bp_write(d, BP_CONTROL, BP_START);
	(void)bp_read(d, BP_ID);
	ret = wait_for_completion_interruptible_timeout(&d->done,
							msecs_to_jiffies(500));
	if (ret <= 0) {
		if (!ret)
			ret = -ETIMEDOUT;
		goto recover;
	}
	status = bp_read(d, BP_STATUS);
	job.error = bp_read(d, BP_ERROR);
	job.crc = bp_read(d, BP_CRC);
	job.output_len = bp_read(d, BP_OUT_LEN);
	if ((status & (BP_BUSY | BP_DONE)) != BP_DONE ||
	    job.crc > 0xffffff ||
	    (status == (BP_DONE | BP_ERR) &&
	     (job.mode != BP_DECODE || job.error != BP_BAD_CRC || job.output_len)) ||
	    (status == BP_DONE &&
	     (job.error || job.output_len != (job.mode == BP_ENCODE ?
					       job.input_len + 3 : job.input_len - 3))) ||
	    (status != BP_DONE && status != (BP_DONE | BP_ERR)) ||
	    job.output_len > BP_MAX_FRAME) {
		ret = -EIO;
		goto recover;
	}
	for (i = 0; i < job.output_len; i += 4) {
		word = bp_read(d, BP_OUTPUT + i);
		for (j = 0; j < 4 && i + j < job.output_len; j++)
			job.output[i + j] = word >> (8 * j);
	}
	ret = 0;
recover:
	/* Reset even on success so no later fd can inherit an IRQ or result. */
	bp_quiesce(d);
unlock:
	mutex_unlock(&d->lock);
	if (!ret && copy_to_user(up, &job, sizeof(job)))
		ret = -EFAULT;
	return ret;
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
	.unlocked_ioctl = bp_ioctl,
#ifdef CONFIG_COMPAT
	.compat_ioctl = compat_ptr_ioctl,
#endif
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
	spin_lock_init(&d->sim_lock);
	init_completion(&d->done);
	INIT_DELAYED_WORK(&d->work, bp_work);
	d->irq = -1;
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
	/* Mask/reset hardware before registering the Linux IRQ handler. */
	bp_quiesce(d);
	if (!d->simulated) {
		d->irq = platform_get_irq(pdev, 0);
		if (d->irq < 0) {
			ret = d->irq;
			goto fail;
		}
		ret = request_irq(d->irq, bp_irq, 0, dev_name(&pdev->dev), d);
		if (ret)
			goto fail;
	}
	d->instance = ida_alloc(&instances, GFP_KERNEL);
	if (d->instance < 0) {
		ret = d->instance;
		goto fail_irq;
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
fail_irq:
	if (!d->simulated)
		free_irq(d->irq, d);
fail:
	kref_put(&d->refs, bp_free);
	return ret;
}

static void bp_remove(struct platform_device *pdev)
{
	struct blepkt_dev *d = platform_get_drvdata(pdev);

	misc_deregister(&d->misc);
	platform_set_drvdata(pdev, NULL);
	mutex_lock(&d->lock);
	d->dead = true;
	bp_quiesce(d);
	if (!d->simulated)
		free_irq(d->irq, d);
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

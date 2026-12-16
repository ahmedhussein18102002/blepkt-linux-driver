// SPDX-License-Identifier: GPL-2.0
#include <linux/init.h>
#include <linux/module.h>

static int __init blepkt_hello_init(void)
{
	pr_info("blepkt: hello from kernel space\n");
	return 0;
}
static void __exit blepkt_hello_exit(void)
{
	pr_info("blepkt: goodbye\n");
}
module_init(blepkt_hello_init);
module_exit(blepkt_hello_exit);
MODULE_LICENSE("GPL");

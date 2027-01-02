// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2026 André Eikmeyer <andre.eikmeyer@kait2en.org>
 * Changed for dynOS in 2027: the CPUs come back outside the list of PM
 * notifiers, and in every sleep, not only in the first one.
 *
 * CPU resume ordering quirk for Apple T2 Macs
 *
 * Apple firmware selects a different suspend path when _OSI("Darwin") is
 * active. On T2 Macs, bringing secondary CPUs online during the kernel's
 * early resume phase can then take several seconds per CPU. Taking them
 * offline before suspend preparation keeps them out of the suspend core's
 * frozen CPU mask. They can be restored normally after platform resume.
 *
 * "After" has to be after the notifier chain, not in it. While the computer
 * wakes, a PCI driver that is probed anew (Bluetooth of the BCM4377) keeps CPU
 * hotplug disabled until its probe is over, and that probe registers a PM
 * notifier: it waits for the end of the chain. A notifier that waits for the
 * CPUs then waits for itself. add_cpu() gives up after 0.62 s for each CPU, so
 * every wake took 4.5 s longer and left one CPU of eight; the next suspend
 * found the mask not empty and went the slow way, 7 s. So a work item does it.
 */

#define pr_fmt(fmt) KBUILD_MODNAME ": " fmt

#include <linux/cpu.h>
#include <linux/cpumask.h>
#include <linux/module.h>
#include <linux/notifier.h>
#include <linux/pci.h>
#include <linux/platform_data/x86/apple.h>
#include <linux/suspend.h>
#include <linux/workqueue.h>

#define PCI_DEVICE_ID_APPLE_T2_BRIDGE 0x1801

#define T2SMP_RETRY_MS	20
#define T2SMP_TRIES	500

/*
 * The CPUs this module took offline. Only the work item and the prepare
 * notifier touch it, and the notifier ends the work item first.
 */
static cpumask_var_t t2smp_offlined_cpus;
static unsigned int t2smp_tries;
static bool t2smp_hold;

static void t2smp_restore_cpus(struct work_struct *work);
static DECLARE_DELAYED_WORK(t2smp_restore_work, t2smp_restore_cpus);

static void t2smp_restore_cpus(struct work_struct *work)
{
	unsigned int cpu;
	int ret = 0;

	for_each_cpu(cpu, t2smp_offlined_cpus) {
		if (READ_ONCE(t2smp_hold))
			return;

		/* Somebody else can have been faster: that is no failure. */
		if (!cpu_online(cpu)) {
			ret = add_cpu(cpu);
			if (ret && !cpu_online(cpu))
				break;
		}

		cpumask_clear_cpu(cpu, t2smp_offlined_cpus);
	}

	if (cpumask_empty(t2smp_offlined_cpus)) {
		pr_info("all CPUs are back\n");
		return;
	}

	if (++t2smp_tries < T2SMP_TRIES)
		queue_delayed_work(system_unbound_wq, &t2smp_restore_work,
				   msecs_to_jiffies(T2SMP_RETRY_MS));
	else
		pr_err("failed to restore CPUs %*pbl: %d\n",
		       cpumask_pr_args(t2smp_offlined_cpus), ret);
}

static void t2smp_offline_cpus(void)
{
	unsigned int cpu;
	unsigned int offlined = 0;
	int ret;

	/* The last wake may not be over: what is still offline just stays so. */
	WRITE_ONCE(t2smp_hold, true);
	cancel_delayed_work_sync(&t2smp_restore_work);

	for_each_present_cpu(cpu) {
		if (cpu == 0 || !cpu_online(cpu))
			continue;

		ret = remove_cpu(cpu);
		if (ret) {
			pr_err("failed to offline CPU%u: %d\n", cpu, ret);
			continue;
		}

		cpumask_set_cpu(cpu, t2smp_offlined_cpus);
		offlined++;
	}

	pr_info("took %u secondary CPUs offline\n", offlined);
}

static void t2smp_restore_soon(void)
{
	t2smp_tries = 0;
	WRITE_ONCE(t2smp_hold, false);
	queue_delayed_work(system_unbound_wq, &t2smp_restore_work, 0);
}

static int t2smp_prepare_notify(struct notifier_block *nb,
				unsigned long action, void *unused)
{
	if (action == PM_SUSPEND_PREPARE)
		t2smp_offline_cpus();

	return NOTIFY_OK;
}

static int t2smp_restore_notify(struct notifier_block *nb,
				unsigned long action, void *unused)
{
	if (action == PM_POST_SUSPEND)
		t2smp_restore_soon();

	return NOTIFY_OK;
}

/*
 * The CPU core PM notifier runs at priority 0. Offline CPUs before it blocks
 * hotplug, then restore them after it enables hotplug again.
 */
static struct notifier_block t2smp_prepare_notifier = {
	.notifier_call = t2smp_prepare_notify,
	.priority = 1,
};

static struct notifier_block t2smp_restore_notifier = {
	.notifier_call = t2smp_restore_notify,
	.priority = -1,
};

static int __init t2smp_init(void)
{
	struct pci_dev *t2;
	int ret;

	if (!x86_apple_machine)
		return -ENODEV;

	t2 = pci_get_device(PCI_VENDOR_ID_APPLE, PCI_DEVICE_ID_APPLE_T2_BRIDGE,
			    NULL);
	if (!t2)
		return -ENODEV;
	pci_dev_put(t2);

	if (!zalloc_cpumask_var(&t2smp_offlined_cpus, GFP_KERNEL))
		return -ENOMEM;

	ret = register_pm_notifier(&t2smp_prepare_notifier);
	if (ret) {
		free_cpumask_var(t2smp_offlined_cpus);
		return ret;
	}

	ret = register_pm_notifier(&t2smp_restore_notifier);
	if (ret) {
		unregister_pm_notifier(&t2smp_prepare_notifier);
		free_cpumask_var(t2smp_offlined_cpus);
		return ret;
	}

	pr_info("initialized\n");
	return 0;
}

static void __exit t2smp_exit(void)
{
	unsigned int cpu;

	unregister_pm_notifier(&t2smp_restore_notifier);
	unregister_pm_notifier(&t2smp_prepare_notifier);
	WRITE_ONCE(t2smp_hold, true);
	cancel_delayed_work_sync(&t2smp_restore_work);
	for_each_cpu(cpu, t2smp_offlined_cpus)
		if (!cpu_online(cpu) && add_cpu(cpu))
			pr_err("CPU%u stays offline\n", cpu);
	free_cpumask_var(t2smp_offlined_cpus);
}

module_init(t2smp_init);
module_exit(t2smp_exit);

MODULE_AUTHOR("Andre Eikmeyer <dev@deq.rocks>");
MODULE_DESCRIPTION("Apple T2 secondary CPU resume ordering quirk");
MODULE_LICENSE("GPL");
MODULE_VERSION("0.1");

MODULE_ALIAS("pci:v0000106Bd00001801sv*sd*bc*sc*i*");

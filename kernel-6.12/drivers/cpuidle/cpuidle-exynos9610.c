// SPDX-License-Identifier: GPL-2.0

#include <linux/bits.h>
#include <linux/context_tracking.h>
#include <linux/cpuidle.h>
#include <linux/cpumask.h>
#include <linux/cpu_pm.h>
#include <linux/delay.h>
#include <linux/init.h>
#include <linux/io.h>
#include <linux/ktime.h>
#include <linux/moduleparam.h>
#include <linux/of.h>
#include <linux/of_address.h>
#include <linux/psci.h>
#include <linux/reboot.h>
#include <linux/slab.h>
#include <linux/spinlock.h>
#include <linux/suspend.h>
#include <asm/cpuidle.h>
#include <asm/memory.h>
#include <asm/suspend.h>

#define EXYNOS9610_PSCI_C2_PARAM	0x00010000U
#define EXYNOS9610_PSCI_CPD_PARAM	0x01000000U

#define EXYNOS9610_CL0_CPU_CFG(n)	(0x2000 + ((n) * 0x80))
#define EXYNOS9610_CL1_CPU_CFG(n)	(0x2200 + ((n) * 0x80))
#define EXYNOS9610_CL1_SYS_PWR_REG	0x1424
#define EXYNOS9610_CL1_CPUSEQ_STAT	0x24a4
#define EXYNOS9610_CL1_CPUSEQ_OPT	0x24a8
#define EXYNOS9610_CPU_PWR_MASK		0xfU
#define EXYNOS9610_CPU_PWR_ON		0xfU
#define EXYNOS9610_CPU_PWR_OFF		0x0U

#define EXYNOS9610_CPUCL1_SHORTSTOP_PA	0x10800820UL

static void __iomem *pmu_base;
static void __iomem *cl1_shortstop;
static DEFINE_RAW_SPINLOCK(exynos9610_cpuidle_lock);
static bool exynos9610_c2_disabled;

static bool c2_enabled;
module_param(c2_enabled, bool, 0644);
static unsigned int c2_cl0_mask = 0xf;
module_param(c2_cl0_mask, uint, 0644);
static bool c2_cl1 = true;
module_param(c2_cl1, bool, 0644);
static bool cpd_enabled;
module_param(cpd_enabled, bool, 0644);
static unsigned int cpd_residency_us = 3000;
module_param(cpd_residency_us, uint, 0644);
static unsigned long cpd_count;
module_param(cpd_count, ulong, 0444);
static unsigned long cpd_fail;
module_param(cpd_fail, ulong, 0444);

static unsigned int cl1_in_c2_mask;
static bool cl1_cpd_active;
static ktime_t cl1_next_wakeup[4];

static int exynos9610_cpd_finisher(unsigned long arg)
{
	phys_addr_t pa_cpu_resume = __pa_symbol_nodebug((unsigned long)cpu_resume);

	return psci_ops.cpu_suspend((u32)arg, pa_cpu_resume);
}

static bool exynos9610_pmu_cpu_off(unsigned int cpu, ktime_t next_wakeup)
{
	unsigned long flags;
	bool do_cpd = false;
	u32 off, val;

	off = (cpu < 4) ? EXYNOS9610_CL0_CPU_CFG(cpu)
			: EXYNOS9610_CL1_CPU_CFG(cpu - 4);

	raw_spin_lock_irqsave(&exynos9610_cpuidle_lock, flags);
	val = readl_relaxed(pmu_base + off);
	val &= ~EXYNOS9610_CPU_PWR_MASK;
	val |= EXYNOS9610_CPU_PWR_OFF;
	writel_relaxed(val, pmu_base + off);

	if (cpu >= 4) {
		unsigned int idx = cpu - 4;

		cl1_next_wakeup[idx] = next_wakeup;
		cl1_in_c2_mask |= BIT(idx);
		if (next_wakeup && READ_ONCE(cpd_enabled) &&
		    cl1_in_c2_mask == 0xf && !cl1_cpd_active) {
			ktime_t now = ktime_get();
			s64 min_us = (s64)READ_ONCE(cpd_residency_us);
			bool all_sleep_long = true;
			unsigned int i;

			for (i = 0; i < 4; i++) {
				if (!cl1_next_wakeup[i] ||
				    ktime_to_us(ktime_sub(cl1_next_wakeup[i], now)) < min_us) {
					all_sleep_long = false;
					break;
				}
			}

			if (all_sleep_long) {
				int tries;

				val = readl(pmu_base + EXYNOS9610_CL1_SYS_PWR_REG);
				val &= ~EXYNOS9610_CPU_PWR_MASK;
				writel(val, pmu_base + EXYNOS9610_CL1_SYS_PWR_REG);

				val = readl(pmu_base + EXYNOS9610_CL1_CPUSEQ_OPT);
				val |= BIT(0);
				val &= ~BIT(4);
				writel(val, pmu_base + EXYNOS9610_CL1_CPUSEQ_OPT);

				for (tries = 0; tries < 100; tries++) {
					if (!(readl(pmu_base + EXYNOS9610_CL1_CPUSEQ_STAT) & BIT(0)))
						break;
					udelay(1);
				}

				cl1_cpd_active = true;
				do_cpd = true;
			}
		}
	}
	raw_spin_unlock_irqrestore(&exynos9610_cpuidle_lock, flags);

	return do_cpd;
}

static void exynos9610_pmu_cpu_on(unsigned int cpu)
{
	unsigned long flags;
	u32 off, val;

	raw_spin_lock_irqsave(&exynos9610_cpuidle_lock, flags);
	if (cpu >= 4) {
		if (cl1_cpd_active) {
			int tries;

			writel(0xffffffffU, cl1_shortstop);

			val = readl(pmu_base + EXYNOS9610_CL1_CPUSEQ_OPT);
			val |= BIT(4);
			val &= ~BIT(0);
			writel(val, pmu_base + EXYNOS9610_CL1_CPUSEQ_OPT);

			for (tries = 0; tries < 100; tries++) {
				if (readl(pmu_base + EXYNOS9610_CL1_CPUSEQ_STAT) & BIT(0))
					break;
				udelay(1);
			}

			val = readl(pmu_base + EXYNOS9610_CL1_SYS_PWR_REG);
			val &= ~EXYNOS9610_CPU_PWR_MASK;
			val |= EXYNOS9610_CPU_PWR_ON;
			writel(val, pmu_base + EXYNOS9610_CL1_SYS_PWR_REG);

			cl1_cpd_active = false;
		}
		cl1_in_c2_mask &= ~BIT(cpu - 4);
		cl1_next_wakeup[cpu - 4] = 0;

		off = EXYNOS9610_CL1_CPU_CFG(cpu - 4);
	} else {
		off = EXYNOS9610_CL0_CPU_CFG(cpu);
	}

	val = readl_relaxed(pmu_base + off);
	val &= ~EXYNOS9610_CPU_PWR_MASK;
	val |= EXYNOS9610_CPU_PWR_ON;
	writel_relaxed(val, pmu_base + off);
	raw_spin_unlock_irqrestore(&exynos9610_cpuidle_lock, flags);
}

static __cpuidle int exynos9610_enter_c2(struct cpuidle_device *dev,
					 struct cpuidle_driver *drv, int index)
{
	ktime_t next = 0;
	bool do_cpd;
	int ret;

	if (READ_ONCE(exynos9610_c2_disabled) || !READ_ONCE(c2_enabled) ||
	    (dev->cpu < 4 && !(READ_ONCE(c2_cl0_mask) & BIT(dev->cpu))) ||
	    (dev->cpu >= 4 && !READ_ONCE(c2_cl1))) {
		ct_cpuidle_enter();
		cpu_do_idle();
		ct_cpuidle_exit();
		return 0;
	}

	if (dev->cpu >= 4)
		next = READ_ONCE(dev->next_hrtimer);

	ret = cpu_pm_enter();
	if (ret)
		return 0;

	do_cpd = exynos9610_pmu_cpu_off(dev->cpu, next);
	if (do_cpd) {
		unsigned long flags;

		ret = cpu_suspend(EXYNOS9610_PSCI_CPD_PARAM,
				  exynos9610_cpd_finisher);
		raw_spin_lock_irqsave(&exynos9610_cpuidle_lock, flags);
		if (ret)
			cpd_fail++;
		else
			cpd_count++;
		raw_spin_unlock_irqrestore(&exynos9610_cpuidle_lock, flags);
	} else {
		ret = psci_cpu_suspend_enter(EXYNOS9610_PSCI_C2_PARAM);
	}
	exynos9610_pmu_cpu_on(dev->cpu);

	cpu_pm_exit();

	return ret ? -1 : index;
}

static __cpuidle int exynos9610_enter_c2_s2idle(struct cpuidle_device *dev,
						struct cpuidle_driver *drv,
						int index)
{
	ktime_t next = 0;
	bool do_cpd;
	int ret;

	if (dev->cpu == 0 || READ_ONCE(exynos9610_c2_disabled) ||
	    !READ_ONCE(c2_enabled) ||
	    (dev->cpu < 4 && !(READ_ONCE(c2_cl0_mask) & BIT(dev->cpu))) ||
	    (dev->cpu >= 4 && !READ_ONCE(c2_cl1))) {
		cpu_do_idle();
		return 0;
	}

	if (dev->cpu >= 4)
		next = 0;

	ret = cpu_pm_enter();
	if (ret) {
		cpu_do_idle();
		return 0;
	}

	do_cpd = exynos9610_pmu_cpu_off(dev->cpu, next);
	if (do_cpd) {
		unsigned long flags;

		ret = cpu_suspend(EXYNOS9610_PSCI_CPD_PARAM,
				  exynos9610_cpd_finisher);
		raw_spin_lock_irqsave(&exynos9610_cpuidle_lock, flags);
		if (ret)
			cpd_fail++;
		else
			cpd_count++;
		raw_spin_unlock_irqrestore(&exynos9610_cpuidle_lock, flags);
	} else {
		ret = psci_cpu_suspend_enter(EXYNOS9610_PSCI_C2_PARAM);
	}
	exynos9610_pmu_cpu_on(dev->cpu);

	cpu_pm_exit();

	return ret ? 0 : index;
}

static struct cpuidle_driver exynos9610_bootcl_driver = {
	.name = "exynos9610_idle_cl0",
	.owner = THIS_MODULE,
	.states[0] = {
		.enter			= exynos9610_enter_c2,
		.exit_latency		= 1,
		.target_residency	= 1,
		.name			= "WFI",
		.desc			= "ARM WFI",
	},
	.states[1] = {
		.enter			= exynos9610_enter_c2,
		.enter_s2idle		= exynos9610_enter_c2_s2idle,
		.exit_latency		= 125,
		.target_residency	= 750,
		.flags			= CPUIDLE_FLAG_TIMER_STOP | CPUIDLE_FLAG_RCU_IDLE,
		.name			= "C2",
		.desc			= "Exynos 9610 CPU power-gating",
	},
	.state_count = 2,
	.safe_state_index = 0,
};

static struct cpuidle_driver exynos9610_nonbootcl_driver = {
	.name = "exynos9610_idle_cl1",
	.owner = THIS_MODULE,
	.states[0] = {
		.enter			= exynos9610_enter_c2,
		.exit_latency		= 1,
		.target_residency	= 1,
		.name			= "WFI",
		.desc			= "ARM WFI",
	},
	.states[1] = {
		.enter			= exynos9610_enter_c2,
		.enter_s2idle		= exynos9610_enter_c2_s2idle,
		.exit_latency		= 105,
		.target_residency	= 2000,
		.flags			= CPUIDLE_FLAG_TIMER_STOP | CPUIDLE_FLAG_RCU_IDLE,
		.name			= "C2",
		.desc			= "Exynos 9610 CPU power-gating",
	},
	.state_count = 2,
	.safe_state_index = 0,
};

static int exynos9610_enter_wfi(struct cpuidle_device *dev,
				struct cpuidle_driver *drv, int index)
{
	cpu_do_idle();
	return 0;
}

static int exynos9610_cpuidle_reboot_nb(struct notifier_block *nb,
					unsigned long action, void *data)
{
	WRITE_ONCE(exynos9610_c2_disabled, true);
	return NOTIFY_DONE;
}

static struct notifier_block exynos9610_reboot_notifier = {
	.notifier_call = exynos9610_cpuidle_reboot_nb,
};

static int exynos9610_cpuidle_pm_nb(struct notifier_block *nb,
				    unsigned long action, void *data)
{
	unsigned long flags;

	switch (action) {
	case PM_SUSPEND_PREPARE:
		if (pm_suspend_target_state == PM_SUSPEND_MEM) {
			WRITE_ONCE(exynos9610_c2_disabled, true);
			raw_spin_lock_irqsave(&exynos9610_cpuidle_lock, flags);
			cl1_in_c2_mask = 0;
			cl1_cpd_active = false;
			memset(cl1_next_wakeup, 0, sizeof(cl1_next_wakeup));
			raw_spin_unlock_irqrestore(&exynos9610_cpuidle_lock, flags);
		}
		break;
	case PM_POST_SUSPEND:
		WRITE_ONCE(exynos9610_c2_disabled, false);
		break;
	}
	return NOTIFY_DONE;
}

static struct notifier_block exynos9610_pm_notifier = {
	.notifier_call = exynos9610_cpuidle_pm_nb,
};

static int __init exynos9610_cpuidle_init(void)
{
	struct device_node *np;
	struct cpumask *cl0_mask, *cl1_mask;
	int cpu, ret;

	np = of_find_compatible_node(NULL, NULL, "samsung,exynos9610-pmu");
	if (!np)
		return -ENODEV;

	if (!psci_ops.cpu_suspend) {
		of_node_put(np);
		return -ENODEV;
	}

	pmu_base = of_iomap(np, 0);
	of_node_put(np);
	if (!pmu_base)
		return -ENOMEM;

	cl1_shortstop = ioremap(EXYNOS9610_CPUCL1_SHORTSTOP_PA, sizeof(u32));
	if (!cl1_shortstop) {
		iounmap(pmu_base);
		return -ENOMEM;
	}

	cl0_mask = kzalloc(cpumask_size(), GFP_KERNEL);
	cl1_mask = kzalloc(cpumask_size(), GFP_KERNEL);
	if (!cl0_mask || !cl1_mask) {
		kfree(cl0_mask);
		kfree(cl1_mask);
		iounmap(cl1_shortstop);
		iounmap(pmu_base);
		return -ENOMEM;
	}

	for_each_possible_cpu(cpu) {
		u32 opt_off = (cpu < 4) ? (EXYNOS9610_CL0_CPU_CFG(cpu) + 8)
					: (EXYNOS9610_CL1_CPU_CFG(cpu - 4) + 8);
		u32 opt = readl_relaxed(pmu_base + opt_off);

		opt &= ~(BIT(12) | 0x3fU);
		opt |= BIT(28) | 0x1fU;
		writel_relaxed(opt, pmu_base + opt_off);

		if (cpu < 4)
			cpumask_set_cpu(cpu, cl0_mask);
		else
			cpumask_set_cpu(cpu, cl1_mask);
	}

	exynos9610_bootcl_driver.states[0].enter = exynos9610_enter_wfi;
	exynos9610_nonbootcl_driver.states[0].enter = exynos9610_enter_wfi;
	exynos9610_bootcl_driver.cpumask = cl0_mask;
	exynos9610_nonbootcl_driver.cpumask = cl1_mask;

	ret = cpuidle_register(&exynos9610_bootcl_driver, NULL);
	if (ret) {
		pr_err("exynos9610-cpuidle: cl0 register failed: %d\n", ret);
		goto err_free;
	}

	ret = cpuidle_register(&exynos9610_nonbootcl_driver, NULL);
	if (ret) {
		pr_err("exynos9610-cpuidle: cl1 register failed: %d\n", ret);
		cpuidle_unregister(&exynos9610_bootcl_driver);
		goto err_free;
	}

	register_reboot_notifier(&exynos9610_reboot_notifier);
	register_pm_notifier(&exynos9610_pm_notifier);
	pr_info("exynos9610-cpuidle: local C2 registered (cl0_mask=0x%x cl1=%d) opt: c0=0x%x c1=0x%x c4=0x%x nc0=0x%x nc1=0x%x\n",
		c2_cl0_mask, c2_cl1,
		readl_relaxed(pmu_base + 0x2008),
		readl_relaxed(pmu_base + 0x2088),
		readl_relaxed(pmu_base + 0x2208),
		readl_relaxed(pmu_base + 0x2408),
		readl_relaxed(pmu_base + 0x2428));
	return 0;

err_free:
	kfree(cl0_mask);
	kfree(cl1_mask);
	iounmap(cl1_shortstop);
	iounmap(pmu_base);
	return ret;
}
device_initcall(exynos9610_cpuidle_init);

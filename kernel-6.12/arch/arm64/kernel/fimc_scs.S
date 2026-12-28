/* SPDX-License-Identifier: GPL-2.0 */
#include <linux/linkage.h>
#include <linux/export.h>
#include <asm/assembler.h>
#include <asm/asm-offsets.h>
#include <asm/scs.h>
#include <asm/thread_info.h>

/* SOFTIRQ_MASK | HARDIRQ_MASK | NMI_MASK */
#define FIMC_IN_INTERRUPT_MASK	0x00ffff00

/*
 * Call into a prebuilt fimc-is2 camera blob that may clobber x18.
 * Entry: x16 = blob function pointer, x0-x7 = arguments.
 * Preserves x0-x7 and NEON regs on entry, x0-x1 on return.
 */
SYM_CODE_START(fimc_scs_blob_call)
	mrs	x9, daif
	msr	daifset, #2

	sub	sp, sp, #48
	stp	x29, x30, [sp, #32]
	add	x29, sp, #32
	str	x9, [sp, #0]		/* saved DAIF */
	str	x18, [sp, #8]		/* saved kernel x18 */

	get_current_task x11
	ldr	w10, [x11, #TSK_TI_PREEMPT]
	tst	w10, #FIMC_IN_INTERRUPT_MASK
	b.eq	1f

	/* Interrupt / softirq context: use per-CPU slot */
	adr_l	x12, fimc_blob_irq_depth
	get_this_cpu_offset x13
	ldr	x14, [x12, x13]		/* prev_depth */
	adr_l	x15, fimc_blob_irq_scs_sp
	ldr	x17, [x15, x13]		/* prev_scs */
	str	x18, [x15, x13]
	add	x10, x14, #1
	str	x10, [x12, x13]
	mov	x10, #1			/* was_irq = 1 */
	str	x10, [sp, #16]
	str	x14, [sp, #24]		/* prev_depth */
	str	x17, [sp, #8]		/* prev_scs (restored on exit if nested) */
	b	2f

1:
	/* Task context: use per-task TSK_TI_SCS_SP + TIF_FIMC_BLOB */
	str	x18, [x11, #TSK_TI_SCS_SP]
	ldr	x12, [x11, #TSK_TI_FLAGS]
	ubfx	x14, x12, #TIF_FIMC_BLOB, #1	/* prev_flag */
	orr	x12, x12, #_TIF_FIMC_BLOB
	str	x12, [x11, #TSK_TI_FLAGS]
	str	xzr, [sp, #16]		/* was_irq = 0 */
	str	x14, [sp, #24]		/* prev_flag */

2:
	msr	daif, x9
	blr	x16
	msr	daifset, #2

	ldr	x10, [sp, #16]		/* was_irq */
	cbz	x10, 3f

	/* Interrupt / softirq exit */
	adr_l	x12, fimc_blob_irq_depth
	get_this_cpu_offset x13
	ldr	x14, [sp, #24]		/* prev_depth */
	str	x14, [x12, x13]
	cbz	x14, 4f
	adr_l	x15, fimc_blob_irq_scs_sp
	ldr	x17, [sp, #8]		/* prev_scs */
	str	x17, [x15, x13]
	mov	x18, x17
	b	5f
4:
	adr_l	x15, fimc_blob_irq_scs_sp
	ldr	x18, [x15, x13]
	b	5f

3:
	/* Task exit */
	get_current_task x11
	ldr	x18, [sp, #8]		/* saved caller kernel x18 */
	ldr	x14, [sp, #24]		/* prev_flag */
	cbnz	x14, 5f
	ldr	x12, [x11, #TSK_TI_FLAGS]
	bic	x12, x12, #_TIF_FIMC_BLOB
	str	x12, [x11, #TSK_TI_FLAGS]

5:
	ldr	x9, [sp, #0]		/* saved DAIF */
	ldp	x29, x30, [sp, #32]
	add	sp, sp, #48
	msr	daif, x9
	ret
SYM_CODE_END(fimc_scs_blob_call)

/*
 * Callback trampoline invoked when a fimc-is2 blob calls back into kernel.
 * Entry: x16 = target kernel function pointer, x0-x7 / v0-v7 = arguments.
 * Preserves x0-x8 and v0-v7 on entry, x0-x1 on return.
 */
SYM_CODE_START(fimc_scs_cb_trampoline)
	mrs	x9, daif
	msr	daifset, #2

	sub	sp, sp, #48
	stp	x29, x30, [sp, #32]
	add	x29, sp, #32
	str	x9, [sp, #0]		/* saved DAIF */
	str	x18, [sp, #8]		/* saved blob x18 */

	adr_l	x12, fimc_blob_irq_depth
	get_this_cpu_offset x13
	ldr	x14, [x12, x13]
	cbz	x14, 1f

	/* Interrupt / softirq callback */
	str	xzr, [x12, x13]
	adr_l	x15, fimc_blob_irq_scs_sp
	ldr	x18, [x15, x13]
	mov	x10, #1			/* was_irq = 1 */
	str	x10, [sp, #16]
	str	x14, [sp, #24]		/* prev_depth */
	b	2f

1:
	/* Task callback */
	get_current_task x11
	ldr	x12, [x11, #TSK_TI_FLAGS]
	bic	x12, x12, #_TIF_FIMC_BLOB
	str	x12, [x11, #TSK_TI_FLAGS]
	ldr	x18, [x11, #TSK_TI_SCS_SP]
	str	xzr, [sp, #16]		/* was_irq = 0 */

2:
	msr	daif, x9
	blr	x16
	msr	daifset, #2

	ldr	x10, [sp, #16]		/* was_irq */
	cbz	x10, 3f

	/* Return to interrupt / softirq blob */
	adr_l	x12, fimc_blob_irq_depth
	get_this_cpu_offset x13
	ldr	x14, [sp, #24]		/* prev_depth */
	str	x14, [x12, x13]
	adr_l	x15, fimc_blob_irq_scs_sp
	str	x18, [x15, x13]
	b	4f

3:
	/* Return to task blob */
	get_current_task x11
	str	x18, [x11, #TSK_TI_SCS_SP]
	ldr	x12, [x11, #TSK_TI_FLAGS]
	orr	x12, x12, #_TIF_FIMC_BLOB
	str	x12, [x11, #TSK_TI_FLAGS]

4:
	ldr	x9, [sp, #0]		/* saved DAIF */
	ldr	x18, [sp, #8]		/* restore blob x18 */
	ldp	x29, x30, [sp, #32]
	add	sp, sp, #48
	msr	daif, x9
	ret
SYM_CODE_END(fimc_scs_cb_trampoline)

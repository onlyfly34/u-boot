// SPDX-License-Identifier: GPL-2.0+
/*
 * Unit test for background jobs
 */

#include <bgjob.h>
#include <env.h>
#include <test/lib.h>
#include <test/ut.h>
#include <linux/delay.h>
#include <linux/errno.h>

static int steps;

/* Does @arg steps, one per udelay(), unless it is told to stop */
static int worker(struct bgjob *job, void *arg)
{
	int loops = (int)(unsigned long)arg;
	int i;

	for (i = 0; i < loops; i++) {
		if (bgjob_should_stop(job))
			return -ECANCELED;
		steps++;
		udelay(10);
	}

	return 0;
}

/* A job runs while the main thread sleeps, and can be waited for */
static int lib_test_bgjob_wait(struct unit_test_state *uts)
{
	struct bgjob *job;

	steps = 0;
	job = bgjob_start("test", worker, (void *)20, BGJOB_BOOT_WAIT);
	ut_assertnonnull(job);
	ut_assert(!bgjob_done(job));
	ut_asserteq(0, steps);

	/* The job advances while the main thread is in udelay() */
	udelay(50);
	ut_assert(steps > 0);
	ut_assert(steps < 20);

	ut_assertok(bgjob_wait(job));
	ut_assert(bgjob_done(job));
	ut_asserteq(20, steps);
	bgjob_free(job);

	return 0;
}
LIB_TEST(lib_test_bgjob_wait, 0);

/* A cancelled job stops early */
static int lib_test_bgjob_cancel(struct unit_test_state *uts)
{
	struct bgjob *job;

	steps = 0;
	job = bgjob_start("test", worker, (void *)1000, BGJOB_BOOT_WAIT);
	ut_assertnonnull(job);
	udelay(50);
	ut_asserteq(-ECANCELED, bgjob_cancel(job));
	ut_assert(bgjob_done(job));
	ut_assert(steps > 0);
	ut_assert(steps < 1000);
	bgjob_free(job);

	return 0;
}
LIB_TEST(lib_test_bgjob_cancel, 0);

/* Before boot: abort or wait by flag, overridden by the environment */
static int lib_test_bgjob_quiesce(struct unit_test_state *uts)
{
	struct bgjob *a, *w;

	steps = 0;
	a = bgjob_start("abort", worker, (void *)1000, BGJOB_BOOT_ABORT);
	w = bgjob_start("wait", worker, (void *)30, BGJOB_BOOT_WAIT);
	ut_assertnonnull(a);
	ut_assertnonnull(w);
	bgjob_quiesce();
	ut_assert(bgjob_done(a));
	ut_assert(bgjob_done(w));
	ut_asserteq(-ECANCELED, bgjob_wait(a));
	ut_assertok(bgjob_wait(w));
	bgjob_free(a);
	bgjob_free(w);

	/* bgjob_on_boot=wait completes a job that asked for abort */
	steps = 0;
	ut_assertok(env_set("bgjob_on_boot", "wait"));
	a = bgjob_start("abort", worker, (void *)30, BGJOB_BOOT_ABORT);
	ut_assertnonnull(a);
	bgjob_quiesce();
	ut_assertok(bgjob_wait(a));
	ut_asserteq(30, steps);
	bgjob_free(a);

	/* bgjob_on_boot=abort stops a job that asked to be completed */
	ut_assertok(env_set("bgjob_on_boot", "abort"));
	w = bgjob_start("wait", worker, (void *)1000, BGJOB_BOOT_WAIT);
	ut_assertnonnull(w);
	bgjob_quiesce();
	ut_asserteq(-ECANCELED, bgjob_wait(w));
	bgjob_free(w);
	ut_assertok(env_set("bgjob_on_boot", NULL));

	return 0;
}
LIB_TEST(lib_test_bgjob_quiesce, 0);

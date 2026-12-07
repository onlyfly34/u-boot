/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * Background jobs: run a slow init step while the main thread goes on
 *
 * A job is a function that runs in its own uthread. The main thread keeps
 * going (to the boot menu, for example) and the job advances whenever a
 * thread calls udelay(). A job can be waited for, or asked to stop. Before an
 * OS is started all jobs are either stopped or completed, see bgjob_quiesce().
 *
 * Without CONFIG_UTHREAD the job function is called directly by bgjob_start(),
 * so users need no #ifdef.
 */
#ifndef _BGJOB_H_
#define _BGJOB_H_

#include <linux/list.h>
#include <linux/types.h>

struct bgjob;

/**
 * typedef bgjob_fn_t - job function
 * @job: the job, to be passed to bgjob_should_stop()
 * @arg: argument given to bgjob_start()
 * Return: 0 on success, -ECANCELED if it stopped early, other -errno on error
 */
typedef int (*bgjob_fn_t)(struct bgjob *job, void *arg);

/* What bgjob_quiesce() does with a job that is still running */
#define BGJOB_BOOT_WAIT		0	/* complete it */
#define BGJOB_BOOT_ABORT	BIT(0)	/* ask it to stop */

#if CONFIG_IS_ENABLED(BGJOB)

/**
 * bgjob_start() - start a job
 * @name: name for messages; not copied
 * @fn: job function
 * @arg: argument for @fn
 * @flags: BGJOB_BOOT_*
 * Return: the job, or NULL if out of memory. Release it with bgjob_free().
 */
struct bgjob *bgjob_start(const char *name, bgjob_fn_t fn, void *arg,
			  unsigned int flags);

/**
 * bgjob_should_stop() - check for a stop request
 *
 * To be called by the job function at points where it can stop and leave the
 * hardware in a defined state.
 */
bool bgjob_should_stop(struct bgjob *job);

/** bgjob_done() - true once the job function has returned */
bool bgjob_done(struct bgjob *job);

/**
 * bgjob_wait() - run the job until it has completed
 * Return: the return value of the job function
 */
int bgjob_wait(struct bgjob *job);

/**
 * bgjob_cancel() - ask the job to stop and run it until it has returned
 * Return: the return value of the job function
 */
int bgjob_cancel(struct bgjob *job);

/** bgjob_free() - release a job; it is cancelled first if still running */
void bgjob_free(struct bgjob *job);

/**
 * bgjob_quiesce() - stop or complete every job before an OS is started
 *
 * Jobs started with BGJOB_BOOT_ABORT are cancelled, the others are completed.
 * The environment variable "bgjob_on_boot" (abort or wait) overrides the flag.
 */
void bgjob_quiesce(void);

#else

static inline struct bgjob *bgjob_start(const char *name, bgjob_fn_t fn,
					void *arg, unsigned int flags)
{
	return NULL;
}

static inline bool bgjob_should_stop(struct bgjob *job) { return false; }
static inline bool bgjob_done(struct bgjob *job) { return true; }
static inline int bgjob_wait(struct bgjob *job) { return 0; }
static inline int bgjob_cancel(struct bgjob *job) { return 0; }
static inline void bgjob_free(struct bgjob *job) { }
static inline void bgjob_quiesce(void) { }

#endif
#endif /* _BGJOB_H_ */

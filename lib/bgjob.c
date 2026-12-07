// SPDX-License-Identifier: GPL-2.0+
/*
 * Background jobs on top of uthread
 */

#include <bgjob.h>
#include <env.h>
#include <log.h>
#include <malloc.h>
#include <uthread.h>
#include <linux/errno.h>
#include <linux/string.h>

struct bgjob {
	struct list_head node;
	const char *name;
	bgjob_fn_t fn;
	void *arg;
	unsigned int flags;
	int ret;
	bool done;
	bool stop;
};

static LIST_HEAD(bgjobs);

static void bgjob_thread(void *arg)
{
	struct bgjob *job = arg;

	job->ret = job->fn(job, job->arg);
	job->done = true;
}

struct bgjob *bgjob_start(const char *name, bgjob_fn_t fn, void *arg,
			  unsigned int flags)
{
	struct bgjob *job;

	job = calloc(1, sizeof(*job));
	if (!job)
		return NULL;

	job->name = name;
	job->fn = fn;
	job->arg = arg;
	job->flags = flags;
	list_add_tail(&job->node, &bgjobs);

	/* Without CONFIG_UTHREAD this calls bgjob_thread() directly */
	if (uthread_create(NULL, bgjob_thread, job, 0, 0)) {
		log_warning("%s: no thread, running now\n", name);
		bgjob_thread(job);
	}

	return job;
}

bool bgjob_should_stop(struct bgjob *job)
{
	return job->stop;
}

bool bgjob_done(struct bgjob *job)
{
	return job->done;
}

int bgjob_wait(struct bgjob *job)
{
	while (!job->done)
		uthread_schedule();

	return job->ret;
}

int bgjob_cancel(struct bgjob *job)
{
	job->stop = true;

	return bgjob_wait(job);
}

void bgjob_free(struct bgjob *job)
{
	if (!job)
		return;

	bgjob_cancel(job);
	list_del(&job->node);
	free(job);
}

void bgjob_quiesce(void)
{
	const char *policy = env_get("bgjob_on_boot");
	struct bgjob *job;
	bool abort;

	list_for_each_entry(job, &bgjobs, node) {
		if (job->done)
			continue;

		abort = job->flags & BGJOB_BOOT_ABORT;
		if (policy && !strcmp(policy, "abort"))
			abort = true;
		else if (policy && !strcmp(policy, "wait"))
			abort = false;

		if (abort) {
			bgjob_cancel(job);
			log_info("%s: stopped before boot\n", job->name);
		} else {
			log_info("%s: waiting before boot\n", job->name);
			bgjob_wait(job);
		}
	}
}

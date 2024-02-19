#ifndef __GSGPU_HELPER_H__
#define __GSGPU_HELPER_H__

#include <drm/gsgpu_drm.h>
#include <drm/gpu_scheduler.h>

#include "gsgpu.h"

/*
 * drm_sched_hw_job_reset() was replaced with drm_seched_stop.
 *
 * fix case 7.
 */
static inline void lg_drm_sched_stop(struct drm_gpu_scheduler *sched,
				     struct drm_sched_job *bad)
{
#if defined(LG_DRM_SCHED_STOP_PRESENT)
	drm_sched_stop(sched, bad);
#else
	drm_sched_hw_job_reset(sched, bad);
#endif
}

#endif /* __GSGPU_HELPER_H__ */

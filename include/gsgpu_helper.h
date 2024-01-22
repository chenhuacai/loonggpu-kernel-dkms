#ifndef __GSGPU_HELPER_H__
#define __GSGPU_HELPER_H__

#include <drm/gsgpu_drm.h>
#include <drm/gpu_scheduler.h>
#include <drm/drm_syncobj.h>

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

/*
 * If the function drm_fb_helper_fill_info() is not present,
 * implement it.
 *
 * fix case 22.
 */
static inline void lg_drm_fb_helper_fill_info(struct fb_info *info,
					      struct drm_fb_helper *fb_helper,
					      struct drm_fb_helper_surface_size *sizes)
{
#if defined(LG_DRM_FB_HELPER_FILL_INFO_PRESENT)
	drm_fb_helper_fill_info(info, fb_helper, sizes);
#else
	struct drm_framebuffer *fb = fb_helper->fb;

	drm_fb_helper_fill_fix(info, fb->pitches[0], fb->format->depth);
	drm_fb_helper_fill_var(info, fb_helper,
			       sizes->fb_width, sizes->fb_height);

	info->par = fb_helper;
	snprintf(info->fix.id, sizeof(info->fix.id), "%sdrmfb",
		 fb_helper->dev->driver->name);
#endif
}

/*
 * fix case 1/10/13
 */
static inline int lg_gsgpu_ttm_bo_device_init(struct gsgpu_device *adev,
					      struct ttm_bo_driver *driver)
{
#if defined(LG_TTM_BO_DEVICE_INIT_HAS_GLOB_ARG)
	return ttm_bo_device_init(&adev->mman.bdev,
				  adev->mman.bo_global_ref.ref.object,
				  driver,
				  adev->ddev->anon_inode->i_mapping,
				  DRM_FILE_PAGE_OFFSET,
				  adev->need_dma32);
#else
	return ttm_bo_device_init(&adev->mman.bdev,
				  driver,
				  adev->ddev->anon_inode->i_mapping,
				  adev->need_dma32);
#endif
}

/*
 * fix case 25.
 */
static inline int lg_ttm_eu_reserve_buffers(struct ww_acquire_ctx *ticket,
					    struct list_head *list, bool intr,
					    struct list_head *dups, bool del_lru)
{
#if defined(LG_TTM_EU_RESERVE_BUFFERS_HAS_DEL_LRU_ARG)
	return ttm_eu_reserve_buffers(ticket, list, intr, dups, del_lru);
#else
	return ttm_eu_reserve_buffers(ticket, list, intr, dups);
#endif
}

/*
 * fix case 26
 */
static inline int lg_drm_syncobj_find_fence(struct drm_file *file_private,
					    u32 handle, u64 point, u64 flags,
					    struct dma_fence **fence)
{
#if defined(LG_DRM_SYNCOBJ_FIND_FENCE_HAS_FLAGS_ARG)
	return drm_syncobj_find_fence(file_private, handle, point, flags, fence);
#else
	return drm_syncobj_find_fence(file_private, handle, fence);
#endif
}

#endif /* __GSGPU_HELPER_H__ */

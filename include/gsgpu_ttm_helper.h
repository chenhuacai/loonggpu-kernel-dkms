#ifndef __GSGPU_TTM_HELPER_H__
#define __GSGPU_TTM_HELPER_H__
#include "gsgpu_ttm_resource_helper.h"

#include "conftest.h"

struct ttm_bo_global_ref;
struct drm_global_reference;
struct gsgpu_device;

#if defined(LG_TTM_BO_DEVICE_INIT_HAS_GLOB_ARG)
#define LG_GSGPU_MMAN_COMPAT_MEMBERS \
        struct ttm_bo_global_ref        bo_global_ref; \
        struct drm_global_reference     mem_global_ref;
#else
#define LG_GSGPU_MMAN_COMPAT_MEMBERS
#endif

/*
 * fix case 1/10/13
 */
#define DRM_FILE_PAGE_OFFSET (0x100000000ULL >> PAGE_SHIFT)

extern int lg_gsgpu_ttm_global_init(struct gsgpu_device *adev);
extern void lg_gsgpu_ttm_global_fini(struct gsgpu_device *adev);

static inline void lg_init_mem_type_system(lg_ttm_manager_t *man)
{
#if !defined(LG_TTM_RESOURCE_MANAGER)
	/* System memory */
	man->flags = TTM_MEMTYPE_FLAG_MAPPABLE;
	man->available_caching = TTM_PL_MASK_CACHING;
	man->default_caching = TTM_PL_FLAG_CACHED;
#endif
}

static inline void lg_init_mem_type_gtt(lg_ttm_manager_t *man,
				const lg_ttm_mem_func_t *func,
				u64 gart_start)
{
#if !defined(LG_TTM_RESOURCE_MANAGER)
	/* GTT memory */
	man->func = func;
	man->gpu_offset = gart_start;
	man->available_caching = TTM_PL_MASK_CACHING;
	man->default_caching = TTM_PL_FLAG_CACHED;
	man->flags = TTM_MEMTYPE_FLAG_MAPPABLE | TTM_MEMTYPE_FLAG_CMA;
#endif
}

static inline void lg_init_mem_type_vram(lg_ttm_manager_t *man,
					const lg_ttm_mem_func_t *func,
					u64 vram_start)
{
#if !defined(LG_TTM_RESOURCE_MANAGER)
	man->func = func;
	man->gpu_offset = vram_start;
	man->flags = TTM_MEMTYPE_FLAG_FIXED | TTM_MEMTYPE_FLAG_MAPPABLE;
	man->available_caching = TTM_PL_FLAG_UNCACHED | TTM_PL_FLAG_WC;
	man->default_caching = TTM_PL_FLAG_WC;
#endif
}

#endif /* __GSGPU_TTM_HELPER_H__ */

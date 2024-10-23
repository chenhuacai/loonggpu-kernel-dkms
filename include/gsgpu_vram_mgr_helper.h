#ifndef __GSGPU_VRAM_MGR_HELPER_H__
#define __GSGPU_VRAM_MGR_HELPER_H__

#if defined(LG_TTM_RESOURCE_MANAGER)
#define lg_vram_mgr_func_setting	.alloc = gsgpu_vram_mgr_new, \
					.free  = gsgpu_vram_mgr_del, \
					.debug = gsgpu_vram_mgr_debug
#else
#define lg_vram_mgr_func_setting	.init = gsgpu_vram_mgr_init, \
					.takedown = gsgpu_vram_mgr_fini, \
					.get_node = gsgpu_vram_mgr_new, \
					.put_node = gsgpu_vram_mgr_del, \
					.debug    = gsgpu_vram_mgr_debug
#endif

static inline struct gsgpu_vram_mgr *lg_man_to_vram_mgr(lg_ttm_manager_t *man)
{
#if defined(LG_TTM_RESOURCE_MANAGER)
	return container_of(man, struct gsgpu_vram_mgr, manager);
#else
	return man->priv;
#endif
}

static inline struct gsgpu_device *vram_mgr_to_gsgpu_device(struct gsgpu_vram_mgr *mgr)
{
#if defined(LG_TTM_RESOURCE_MANAGER)
	return container_of(mgr, struct gsgpu_device, mman.vram_mgr);
#endif
	return NULL;
}

static inline struct gsgpu_device *lg_vram_mgr_man_to_gsgpu(lg_ttm_manager_t *man, struct gsgpu_vram_mgr *mgr)
{
#if !defined(LG_TTM_RESOURCE_MANAGER)
	return gsgpu_ttm_adev(man->bdev);
#else
	return vram_mgr_to_gsgpu_device(mgr);
#endif
}

#if defined(LG_TTM_RESOURCE_MANAGER)
#define lg_vram_mgr_init_mgr(man, mgr)	mgr = container_of(man, struct gsgpu_vram_mgr, manager);
#else
#define lg_vram_mgr_init_mgr(man, mgr)	mgr = kzalloc(sizeof(*mgr), GFP_KERNEL); \
					if (!mgr) \
						return -ENOMEM;
#endif

static inline int lg_vram_mgr_init(struct gsgpu_device *adev)
{
#if defined(LG_TTM_BO_INIT_MM)
	return ttm_bo_init_mm(&adev->mman.bdev, TTM_PL_VRAM,
			adev->gmc.real_vram_size >> PAGE_SHIFT);
#else
	return gsgpu_vram_mgr_init(&adev->mman.vram_mgr.manager,
		adev->gmc.real_vram_size >> PAGE_SHIFT);
#endif
}

static inline void lg_vram_mgr_init_man_func(lg_ttm_manager_t *man, u64 size, const lg_ttm_mem_func_t *func)
{
#if !defined(LG_TTM_BO_INIT_MM)
	man->func = func;
	ttm_resource_manager_init(man, size);
#endif
}

static inline void lg_vram_mgr_init_drv_ptr_used(lg_ttm_manager_t *man, struct gsgpu_vram_mgr *mgr)
{
#if !defined(LG_TTM_BO_INIT_MM)
	ttm_set_driver_manager(&container_of(mgr, struct gsgpu_device, mman.vram_mgr)->mman.bdev,
				TTM_PL_VRAM, &mgr->manager);
	ttm_resource_manager_set_used(man, true);
#else
	man->priv = mgr;
#endif
}

static inline void lg_gsgpu_vram_mgr_fini(struct gsgpu_device *adev)
{
#if !defined(LG_TTM_BO_CLEAN_MM)
	gsgpu_vram_mgr_fini(&adev->mman.vram_mgr.manager);
#endif
}

static inline int lg_vram_mgr_fini_clean(lg_ttm_manager_t *man, struct gsgpu_vram_mgr *mgr)
{
#if !defined(LG_TTM_BO_CLEAN_MM)
	ttm_resource_manager_set_used(man, false);
	return ttm_resource_manager_force_list_clean(&vram_mgr_to_gsgpu_device(mgr)->mman.bdev, man);
#endif
	return 0;
}

static inline void lg_vram_mgr_fini_free(lg_ttm_manager_t *man, struct gsgpu_vram_mgr *mgr)
{
#if !defined(LG_TTM_BO_CLEAN_MM)
	ttm_resource_manager_cleanup(man);
	ttm_set_driver_manager(&vram_mgr_to_gsgpu_device(mgr)->mman.bdev, TTM_PL_VRAM, NULL);
#else
	kfree(mgr);
	man->priv = NULL;
#endif
}

#endif

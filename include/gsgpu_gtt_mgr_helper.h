#ifndef __GSGPU_GTT_MGR_HELPER_H__
#define __GSGPU_GTT_MGR_HELPER_H__

static inline struct gsgpu_device *lg_gtt_mgr_man_to_adev(lg_ttm_manager_t *man,
						struct gsgpu_gtt_mgr *gtt_mgr)
{
#if defined(LG_TTM_RESOURCE_MANAGER)
	return container_of(gtt_mgr, struct gsgpu_device, mman.gtt_mgr);
#else
	return gsgpu_ttm_adev(man->bdev);
#endif
}

static inline void lg_gtt_mgr_set_man_priv(lg_ttm_manager_t *man,
					   struct gsgpu_gtt_mgr *mgr)
{
#if !defined(LG_TTM_RESOURCE_MANAGER)
	man->priv = mgr;
#endif
}

static inline void lg_gtt_mgr_fini_free_mgr(struct gsgpu_gtt_mgr *mgr)
{
#if !defined(LG_TTM_RESOURCE_MANAGER)
	kfree(mgr);
#endif
}

#if defined(LG_TTM_RESOURCE_MANAGER)
#define lg_gtt_mgr_set_funcs	.alloc = gsgpu_gtt_mgr_new, \
				.free = gsgpu_gtt_mgr_del, \
				.debug = gsgpu_gtt_mgr_debug
#else
#define lg_gtt_mgr_set_funcs	.init = gsgpu_gtt_mgr_init, \
				.takedown = gsgpu_gtt_mgr_fini, \
				.get_node = gsgpu_gtt_mgr_new, \
				.put_node = gsgpu_gtt_mgr_del, \
				.debug = gsgpu_gtt_mgr_debug
#endif

static inline lg_ttm_manager_t *lg_bdev_to_ttm_man(struct ttm_bo_device *bdev, int mem_type)
{
#if defined(LG_TTM_RESOURCE_MANAGER)
	return ttm_manager_type(bdev, mem_type);
#else
	return &bdev->man[mem_type];
#endif
}

static inline uint64_t lg_bdev_to_gpu_offset(struct ttm_bo_device *bdev, int mem_type)
{
#if defined(LG_TTM_RESOURCE_MANAGER)
	return gsgpu_ttm_domain_start(gsgpu_ttm_adev(bdev), mem_type);
#else
	return bdev->man[mem_type].gpu_offset;
#endif
}

static inline struct gsgpu_gtt_mgr *lg_man_to_gtt_mgr(lg_ttm_manager_t *man)
{
#if defined(LG_TTM_RESOURCE_MANAGER)
	return container_of(man, struct gsgpu_gtt_mgr, manager);
#else
	return man->priv;
#endif
}

#if defined(LG_TTM_RESOURCE_MANAGER)
#define lg_gtt_mgr_init_mgr(man, mgr)  mgr = container_of(man, struct gsgpu_gtt_mgr, manager);
#else
#define lg_gtt_mgr_init_mgr(man, mgr)	mgr = kzalloc(sizeof(*mgr), GFP_KERNEL); \
					if (!mgr)                                \
						return -ENOMEM;
#endif

static inline void lg_gtt_mgr_func_setting(lg_ttm_manager_t *man,
					   struct gsgpu_device *adev,
                                           const lg_ttm_mem_func_t *gsgpu_gtt_mgr_func,
					   unsigned long size)
{
#if !defined(LG_TTM_BO_INIT_MM)
	man->use_tt = true;
	man->func = gsgpu_gtt_mgr_func;
#if defined(LG_TTM_RESOURCE_MANAGER_INIT_HAS_BDEV)
	ttm_resource_manager_init(man, &adev->mman.bdev, size);
#else
	ttm_resource_manager_init(man, size);
#endif
#endif
}

static inline void lg_gtt_mgr_init_set_man_and_used(lg_ttm_manager_t *man,
					struct ttm_bo_device *bdev)
{
#if !defined(LG_TTM_BO_INIT_MM)
	ttm_set_driver_manager(bdev, TTM_PL_TT, man);
	ttm_resource_manager_set_used(man, true);
#endif
}

static inline int lg_gtt_mgr_init(struct gsgpu_device *adev, uint64_t gtt_size)
{
#if defined(LG_TTM_BO_INIT_MM)
	return ttm_bo_init_mm(&adev->mman.bdev, TTM_PL_TT, gtt_size);
#else
	return gsgpu_gtt_mgr_init(&adev->mman.gtt_mgr.manager, gtt_size);
#endif
}

static inline int lg_gtt_mgr_fini_set_used_clean_list(lg_ttm_manager_t *man,
					struct ttm_bo_device *bdev)
{
#if !defined(LG_TTM_BO_CLEAN_MM)
	ttm_resource_manager_set_used(man, false);
#if defined(LG_TTM_RESOURCE_MANAGER_EVICT_ALL)
	return ttm_resource_manager_evict_all(bdev, man);
#else
	return ttm_resource_manager_force_list_clean(bdev, man);
#endif
#endif
	return 0;
}

static inline void lg_gtt_mgr_fini_clean_up(lg_ttm_manager_t *man,
					struct ttm_bo_device *bdev)
{
#if !defined(LG_TTM_BO_CLEAN_MM)
	ttm_resource_manager_cleanup(man);
	ttm_set_driver_manager(bdev, TTM_PL_TT, NULL);
#endif
}

static inline void lg_gsgpu_gtt_mgr_fini(struct gsgpu_device *adev)
{
#if !defined(LG_TTM_BO_CLEAN_MM)
	gsgpu_gtt_mgr_fini(&adev->mman.gtt_mgr.manager);
#endif
}

static inline void lg_ttm_bo_clean_mm(struct gsgpu_device *adev, int type)
{
#if defined(LG_TTM_BO_CLEAN_MM)
	ttm_bo_clean_mm(&adev->mman.bdev, type);
#else
	ttm_range_man_fini(&adev->mman.bdev, type);
#endif
}

#if defined(LG_TTM_RESOURCE_ALLOC)
#define LG_GTT_MGR_NEW_RET_VAL -ENOSPC
#else
#define LG_GTT_MGR_NEW_RET_VAL 0
#endif

static inline phys_addr_t lg_get_bus_placement_base(lg_ttm_mem_t *mem, struct gsgpu_device *adev)
{
#if defined(LG_TTM_BUS_PLACEMENT_HAS_SIZE)
	return mem->bus.base;
#else
	return adev->gmc.aper_base;
#endif
}

static inline void lg_gsgpu_ttm_alloc_gart_set_bo_offset(struct ttm_buffer_object *bo)
{
#if defined(LG_TTM_BUFFER_OBJ_HAS_OFFSET)
	bo->offset = (bo->mem.start << PAGE_SHIFT) +
		lg_bdev_to_ttm_man(bo->bdev, bo->mem.mem_type)->gpu_offset;
#endif
}

static inline uint64_t lg_gsgpu_ttm_alloc_gart_get_bo_offset(struct gsgpu_device *adev,
                                                            struct ttm_buffer_object *bo)
{
#if defined(LG_TTM_BUFFER_OBJ_HAS_OFFSET)
	return bo->offset;
#else
	return (bo->mem.start << PAGE_SHIFT) +
		gsgpu_ttm_domain_start(adev, bo->mem.mem_type);
#endif
}

#endif /* __GSGPU_GTT_MGR_HELPER_H__ */

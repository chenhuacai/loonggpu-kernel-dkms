#include "gsgpu.h"


lg_dma_resv_t *lg_gsgpu_gem_prime_res_obj(struct drm_gem_object *obj)
{
	struct gsgpu_bo *bo = gem_to_gsgpu_bo(obj);

	return to_dma_resv(bo);
}

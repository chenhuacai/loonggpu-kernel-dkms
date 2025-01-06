// SPDX-License-Identifier: MIT
/*
 * Copyright 2014 Advanced Micro Devices, Inc.
 *
 * Permission is hereby granted, free of charge, to any person obtaining a
 * copy of this software and associated documentation files (the "Software"),
 * to deal in the Software without restriction, including without limitation
 * the rights to use, copy, modify, merge, publish, distribute, sublicense,
 * and/or sell copies of the Software, and to permit persons to whom the
 * Software is furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.  IN NO EVENT SHALL
 * THE COPYRIGHT HOLDER(S) OR AUTHOR(S) BE LIABLE FOR ANY CLAIM, DAMAGES OR
 * OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE,
 * ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR
 * OTHER DEALINGS IN THE SOFTWARE.
 */

#include "gsgpu_lgkcd.h"
#include "loongson_pcie.h"
#include "loongson_shared.h"

#include "gsgpu.h"
#include "gsgpu_gfx.h"
#include "gsgpu_dma_buf.h"
#include <linux/module.h>
#include <linux/dma-buf.h>
#include "gsgpu_xgmi.h"
#include <uapi/linux/kcd_ioctl.h>
#include "gsgpu_ras.h"
#include "gsgpu_umc.h"
#include "gsgpu_reset.h"

/* Total memory size in system memory and all GPU VRAM. Used to
 * estimate worst case amount of memory to reserve for page tables
 */
uint64_t gsgpu_lgkcd_total_mem_size;

static bool kcd_initialized;

int gsgpu_lgkcd_init(void)
{
	struct sysinfo si;
	int ret;

	si_meminfo(&si);
	gsgpu_lgkcd_total_mem_size = si.freeram - si.freehigh;
	gsgpu_lgkcd_total_mem_size *= si.mem_unit;

	ret = kgd2kcd_init();
	kcd_initialized = !ret;

	return ret;
}

void gsgpu_lgkcd_fini(void)
{
	if (kcd_initialized) {
		kgd2kcd_exit();
		kcd_initialized = false;
	}
}

void gsgpu_lgkcd_device_probe(struct gsgpu_device *adev)
{
	bool vf = gsgpu_sriov_vf(adev);

	if (!kcd_initialized)
		return;

	adev->kcd.dev = kgd2kcd_probe(adev, vf);
}

/**
 * gsgpu_doorbell_get_kcd_info - Report doorbell configuration required to
 *                                setup lgkcd
 *
 * @adev: gsgpu_device pointer
 * @aperture_base: output returning doorbell aperture base physical address
 * @aperture_size: output returning doorbell aperture size in bytes
 * @start_offset: output returning # of doorbell bytes reserved for gsgpu.
 *
 * gsgpu and lgkcd share the doorbell aperture. gsgpu sets it up,
 * takes doorbells required for its own rings and reports the setup to lgkcd.
 * gsgpu reserved doorbells are at the start of the doorbell aperture.
 */
static void gsgpu_doorbell_get_kcd_info(struct gsgpu_device *adev,
					 phys_addr_t *aperture_base,
					 size_t *aperture_size,
					 size_t *start_offset)
{
	/*
	 * The first num_kernel_doorbells are used by gsgpu.
	 * lgkcd takes whatever's left in the aperture.
	 */
	if (adev->enable_mes) {
		/*
		 * With MES enabled, we only need to initialize
		 * the base address. The size and offset are
		 * not initialized as GSGPU manages the whole
		 * doorbell space.
		 */
		*aperture_base = adev->doorbell.base;
		*aperture_size = 0;
		*start_offset = 0;
	} else if (adev->doorbell.size > adev->doorbell.num_kernel_doorbells *
						sizeof(u32)) {
		*aperture_base = adev->doorbell.base;
		*aperture_size = adev->doorbell.size;
		*start_offset = adev->doorbell.num_kernel_doorbells * sizeof(u32);
	} else {
		*aperture_base = 0;
		*aperture_size = 0;
		*start_offset = 0;
	}
}


static void gsgpu_lgkcd_reset_work(struct work_struct *work)
{
	struct gsgpu_device *adev = container_of(work, struct gsgpu_device,
						  kcd.reset_work);

	struct gsgpu_reset_context reset_context;

	memset(&reset_context, 0, sizeof(reset_context));

	reset_context.method = LOONGSON_RESET_METHOD_NONE;
	reset_context.reset_req_dev = adev;
	clear_bit(GSGPU_NEED_FULL_RESET, &reset_context.flags);

	gsgpu_device_gpu_recover(adev, NULL, &reset_context);
}

void gsgpu_lgkcd_device_init(struct gsgpu_device *adev)
{
	int i;
	int last_valid_bit;

	gsgpu_lgkcd_gpuvm_init_mem_limits();

	if (adev->kcd.dev) {
		struct kgd2kcd_shared_resources gpu_resources = {
			.compute_vmid_bitmap =
				((1 << GSGPU_NUM_VMID) - 1) -
				((1 << adev->vm_manager.first_kcd_vmid) - 1),
			.num_pipe_per_mec = adev->gfx.mec.num_pipe_per_mec,
			.num_queue_per_pipe = adev->gfx.mec.num_queue_per_pipe,
			.gpuvm_size = min(adev->vm_manager.max_pfn
					  << GSGPU_GPU_PAGE_SHIFT,
					  GSGPU_GMC_HOLE_START),
			.drm_render_minor = adev_to_drm(adev)->render->index,
			.sdma_doorbell_idx = adev->doorbell_index.sdma_engine,
			.enable_mes = adev->enable_mes,
		};

		/* this is going to have a few of the MSBs set that we need to
		 * clear
		 */
		bitmap_complement(gpu_resources.cp_queue_bitmap,
				  adev->gfx.mec_bitmap[0].queue_bitmap,
				  KGD_MAX_QUEUES);

		/* According to linux/bitmap.h we shouldn't use bitmap_clear if
		 * nbits is not compile time constant
		 */
		last_valid_bit = 1 /* only first MEC can have compute queues */
				* adev->gfx.mec.num_pipe_per_mec
				* adev->gfx.mec.num_queue_per_pipe;
		for (i = last_valid_bit; i < KGD_MAX_QUEUES; ++i)
			clear_bit(i, gpu_resources.cp_queue_bitmap);

		gsgpu_doorbell_get_kcd_info(adev,
				&gpu_resources.doorbell_physical_address,
				&gpu_resources.doorbell_aperture_size,
				&gpu_resources.doorbell_start_offset);

		/* Since SOC15, BIF starts to statically use the
		 * lower 12 bits of doorbell addresses for routing
		 * based on settings in registers like
		 * SDMA0_DOORBELL_RANGE etc..
		 * In order to route a doorbell to CP engine, the lower
		 * 12 bits of its address has to be outside the range
		 * set for SDMA, VCN, and IH blocks.
		 */
		if (adev->asic_type >= CHIP_VEGA10) {
			gpu_resources.non_cp_doorbells_start =
					adev->doorbell_index.first_non_cp;
			gpu_resources.non_cp_doorbells_end =
					adev->doorbell_index.last_non_cp;
		}

		adev->kcd.init_complete = kgd2kcd_device_init(adev->kcd.dev,
							&gpu_resources);

		gsgpu_lgkcd_total_mem_size += adev->gmc.real_vram_size;

		INIT_WORK(&adev->kcd.reset_work, gsgpu_lgkcd_reset_work);
	}
}

void gsgpu_lgkcd_device_fini_sw(struct gsgpu_device *adev)
{
	if (adev->kcd.dev) {
		kgd2kcd_device_exit(adev->kcd.dev);
		adev->kcd.dev = NULL;
		gsgpu_lgkcd_total_mem_size -= adev->gmc.real_vram_size;
	}
}

void gsgpu_lgkcd_interrupt(struct gsgpu_device *adev,
		const void *ih_ring_entry)
{
	if (adev->kcd.dev)
		kgd2kcd_interrupt(adev->kcd.dev, ih_ring_entry);
}

void gsgpu_lgkcd_suspend(struct gsgpu_device *adev, bool run_pm)
{
	if (adev->kcd.dev)
		kgd2kcd_suspend(adev->kcd.dev, run_pm);
}

int gsgpu_lgkcd_resume(struct gsgpu_device *adev, bool run_pm)
{
	int r = 0;

	if (adev->kcd.dev)
		r = kgd2kcd_resume(adev->kcd.dev, run_pm);

	return r;
}

int gsgpu_lgkcd_pre_reset(struct gsgpu_device *adev)
{
	int r = 0;

	if (adev->kcd.dev)
		r = kgd2kcd_pre_reset(adev->kcd.dev);

	return r;
}

int gsgpu_lgkcd_post_reset(struct gsgpu_device *adev)
{
	int r = 0;

	if (adev->kcd.dev)
		r = kgd2kcd_post_reset(adev->kcd.dev);

	return r;
}

void gsgpu_lgkcd_gpu_reset(struct gsgpu_device *adev)
{
	if (gsgpu_device_should_recover_gpu(adev))
		gsgpu_reset_domain_schedule(adev->reset_domain,
					     &adev->kcd.reset_work);
}

int gsgpu_lgkcd_alloc_gtt_mem(struct gsgpu_device *adev, size_t size,
				void **mem_obj, uint64_t *gpu_addr,
				void **cpu_ptr, bool cp_mqd_gfx9)
{
	struct gsgpu_bo *bo = NULL;
	struct gsgpu_bo_param bp;
	int r;
	void *cpu_ptr_tmp = NULL;

	memset(&bp, 0, sizeof(bp));
	bp.size = size;
	bp.byte_align = PAGE_SIZE;
	bp.domain = GSGPU_GEM_DOMAIN_GTT;
	bp.flags = GSGPU_GEM_CREATE_CPU_GTT_USWC;
	bp.type = ttm_bo_type_kernel;
	bp.resv = NULL;
	bp.bo_ptr_size = sizeof(struct gsgpu_bo);

	if (cp_mqd_gfx9)
		bp.flags |= GSGPU_GEM_CREATE_CP_MQD_GFX9;

	r = gsgpu_bo_create(adev, &bp, &bo);
	if (r) {
		dev_err(adev->dev,
			"failed to allocate BO for lgkcd (%d)\n", r);
		return r;
	}

	/* map the buffer */
	r = gsgpu_bo_reserve(bo, true);
	if (r) {
		dev_err(adev->dev, "(%d) failed to reserve bo for lgkcd\n", r);
		goto allocate_mem_reserve_bo_failed;
	}

	r = gsgpu_bo_pin(bo, GSGPU_GEM_DOMAIN_GTT);
	if (r) {
		dev_err(adev->dev, "(%d) failed to pin bo for lgkcd\n", r);
		goto allocate_mem_pin_bo_failed;
	}

	r = gsgpu_ttm_alloc_gart(&bo->tbo);
	if (r) {
		dev_err(adev->dev, "%p bind failed\n", bo);
		goto allocate_mem_kmap_bo_failed;
	}

	r = gsgpu_bo_kmap(bo, &cpu_ptr_tmp);
	if (r) {
		dev_err(adev->dev,
			"(%d) failed to map bo to kernel for lgkcd\n", r);
		goto allocate_mem_kmap_bo_failed;
	}

	*mem_obj = bo;
	*gpu_addr = gsgpu_bo_gpu_offset(bo);
	*cpu_ptr = cpu_ptr_tmp;

	gsgpu_bo_unreserve(bo);

	return 0;

allocate_mem_kmap_bo_failed:
	gsgpu_bo_unpin(bo);
allocate_mem_pin_bo_failed:
	gsgpu_bo_unreserve(bo);
allocate_mem_reserve_bo_failed:
	gsgpu_bo_unref(&bo);

	return r;
}

void gsgpu_lgkcd_free_gtt_mem(struct gsgpu_device *adev, void *mem_obj)
{
	struct gsgpu_bo *bo = (struct gsgpu_bo *) mem_obj;

	gsgpu_bo_reserve(bo, true);
	gsgpu_bo_kunmap(bo);
	gsgpu_bo_unpin(bo);
	gsgpu_bo_unreserve(bo);
	gsgpu_bo_unref(&(bo));
}

int gsgpu_lgkcd_alloc_gws(struct gsgpu_device *adev, size_t size,
				void **mem_obj)
{
	struct gsgpu_bo *bo = NULL;
	struct gsgpu_bo_user *ubo;
	struct gsgpu_bo_param bp;
	int r;

	memset(&bp, 0, sizeof(bp));
	bp.size = size;
	bp.byte_align = 1;
	bp.domain = GSGPU_GEM_DOMAIN_GWS;
	bp.flags = GSGPU_GEM_CREATE_NO_CPU_ACCESS;
	bp.type = ttm_bo_type_device;
	bp.resv = NULL;
	bp.bo_ptr_size = sizeof(struct gsgpu_bo);

	r = gsgpu_bo_create_user(adev, &bp, &ubo);
	if (r) {
		dev_err(adev->dev,
			"failed to allocate gws BO for lgkcd (%d)\n", r);
		return r;
	}

	bo = &ubo->bo;
	*mem_obj = bo;
	return 0;
}

void gsgpu_lgkcd_free_gws(struct gsgpu_device *adev, void *mem_obj)
{
	struct gsgpu_bo *bo = (struct gsgpu_bo *)mem_obj;

	gsgpu_bo_unref(&bo);
}

uint32_t gsgpu_lgkcd_get_fw_version(struct gsgpu_device *adev,
				      enum kgd_engine_type type)
{
	switch (type) {
	case KGD_ENGINE_PFP:
		return adev->gfx.pfp_fw_version;

	case KGD_ENGINE_ME:
		return adev->gfx.me_fw_version;

	case KGD_ENGINE_CE:
		return adev->gfx.ce_fw_version;

	case KGD_ENGINE_MEC1:
		return adev->gfx.mec_fw_version;

	case KGD_ENGINE_MEC2:
		return adev->gfx.mec2_fw_version;

	case KGD_ENGINE_RLC:
		return adev->gfx.rlc_fw_version;

	case KGD_ENGINE_SDMA1:
		return adev->sdma.instance[0].fw_version;

	case KGD_ENGINE_SDMA2:
		return adev->sdma.instance[1].fw_version;

	default:
		return 0;
	}

	return 0;
}

void gsgpu_lgkcd_get_local_mem_info(struct gsgpu_device *adev,
				      struct kcd_local_mem_info *mem_info,
				      struct gsgpu_xcp *xcp)
{
	memset(mem_info, 0, sizeof(*mem_info));

	if (xcp) {
		if (adev->gmc.real_vram_size == adev->gmc.visible_vram_size)
			mem_info->local_mem_size_public =
					KCD_XCP_MEMORY_SIZE(adev, xcp->id);
		else
			mem_info->local_mem_size_private =
					KCD_XCP_MEMORY_SIZE(adev, xcp->id);
	} else {
		mem_info->local_mem_size_public = adev->gmc.visible_vram_size;
		mem_info->local_mem_size_private = adev->gmc.real_vram_size -
						adev->gmc.visible_vram_size;
	}
	mem_info->vram_width = adev->gmc.vram_width;

	pr_debug("Address base: %pap public 0x%llx private 0x%llx\n",
			&adev->gmc.aper_base,
			mem_info->local_mem_size_public,
			mem_info->local_mem_size_private);

	if (adev->pm.dpm_enabled) {
		if (gsgpu_emu_mode == 1)
			mem_info->mem_clk_max = 0;
		else
			mem_info->mem_clk_max = gsgpu_dpm_get_mclk(adev, false) / 100;
	} else
		mem_info->mem_clk_max = 100;
}

uint64_t gsgpu_lgkcd_get_gpu_clock_counter(struct gsgpu_device *adev)
{
	if (adev->gfx.funcs->get_gpu_clock_counter)
		return adev->gfx.funcs->get_gpu_clock_counter(adev);
	return 0;
}

uint32_t gsgpu_lgkcd_get_max_engine_clock_in_mhz(struct gsgpu_device *adev)
{
	/* the sclk is in quantas of 10kHz */
	if (adev->pm.dpm_enabled)
		return gsgpu_dpm_get_sclk(adev, false) / 100;
	else
		return 100;
}

void gsgpu_lgkcd_get_cu_info(struct gsgpu_device *adev, struct kcd_cu_info *cu_info)
{
	struct gsgpu_cu_info acu_info = adev->gfx.cu_info;

	memset(cu_info, 0, sizeof(*cu_info));
	if (sizeof(cu_info->cu_bitmap) != sizeof(acu_info.bitmap))
		return;

	cu_info->cu_active_number = acu_info.number;
	cu_info->cu_ao_mask = acu_info.ao_cu_mask;
	memcpy(&cu_info->cu_bitmap[0], &acu_info.bitmap[0],
	       sizeof(cu_info->cu_bitmap));
	cu_info->num_shader_engines = adev->gfx.config.max_shader_engines;
	cu_info->num_shader_arrays_per_engine = adev->gfx.config.max_sh_per_se;
	cu_info->num_cu_per_sh = adev->gfx.config.max_cu_per_sh;
	cu_info->simd_per_cu = acu_info.simd_per_cu;
	cu_info->max_waves_per_simd = acu_info.max_waves_per_simd;
	cu_info->wave_front_size = acu_info.wave_front_size;
	cu_info->max_scratch_slots_per_cu = acu_info.max_scratch_slots_per_cu;
	cu_info->lds_size = acu_info.lds_size;
}

int gsgpu_lgkcd_get_dmabuf_info(struct gsgpu_device *adev, int dma_buf_fd,
				  struct gsgpu_device **dmabuf_adev,
				  uint64_t *bo_size, void *metadata_buffer,
				  size_t buffer_size, uint32_t *metadata_size,
				  uint32_t *flags, int8_t *xcp_id)
{
	struct dma_buf *dma_buf;
	struct drm_gem_object *obj;
	struct gsgpu_bo *bo;
	uint64_t metadata_flags;
	int r = -EINVAL;

	dma_buf = dma_buf_get(dma_buf_fd);
	if (IS_ERR(dma_buf))
		return PTR_ERR(dma_buf);

	if (dma_buf->ops != &gsgpu_dmabuf_ops)
		/* Can't handle non-graphics buffers */
		goto out_put;

	obj = dma_buf->priv;
	if (obj->dev->driver != adev_to_drm(adev)->driver)
		/* Can't handle buffers from different drivers */
		goto out_put;

	adev = drm_to_adev(obj->dev);
	bo = gem_to_gsgpu_bo(obj);
	if (!(bo->preferred_domains & (GSGPU_GEM_DOMAIN_VRAM |
				    GSGPU_GEM_DOMAIN_GTT)))
		/* Only VRAM and GTT BOs are supported */
		goto out_put;

	r = 0;
	if (dmabuf_adev)
		*dmabuf_adev = adev;
	if (bo_size)
		*bo_size = gsgpu_bo_size(bo);
	if (metadata_buffer)
		r = gsgpu_bo_get_metadata(bo, metadata_buffer, buffer_size,
					   metadata_size, &metadata_flags);
	if (flags) {
		*flags = (bo->preferred_domains & GSGPU_GEM_DOMAIN_VRAM) ?
				KCD_IOC_ALLOC_MEM_FLAGS_VRAM
				: KCD_IOC_ALLOC_MEM_FLAGS_GTT;

		if (bo->flags & GSGPU_GEM_CREATE_CPU_ACCESS_REQUIRED)
			*flags |= KCD_IOC_ALLOC_MEM_FLAGS_PUBLIC;
	}
	if (xcp_id)
		*xcp_id = bo->xcp_id;

out_put:
	dma_buf_put(dma_buf);
	return r;
}

uint8_t gsgpu_lgkcd_get_xgmi_hops_count(struct gsgpu_device *dst,
					  struct gsgpu_device *src)
{
	struct gsgpu_device *peer_adev = src;
	struct gsgpu_device *adev = dst;
	int ret = gsgpu_xgmi_get_hops_count(adev, peer_adev);

	if (ret < 0) {
		DRM_ERROR("gsgpu: failed to get  xgmi hops count between node %d and %d. ret = %d\n",
			adev->gmc.xgmi.physical_node_id,
			peer_adev->gmc.xgmi.physical_node_id, ret);
		ret = 0;
	}
	return  (uint8_t)ret;
}

int gsgpu_lgkcd_get_xgmi_bandwidth_mbytes(struct gsgpu_device *dst,
					    struct gsgpu_device *src,
					    bool is_min)
{
	struct gsgpu_device *adev = dst, *peer_adev;
	int num_links;

	if (adev->asic_type != CHIP_ALDEBARAN)
		return 0;

	if (src)
		peer_adev = src;

	/* num links returns 0 for indirect peers since indirect route is unknown. */
	num_links = is_min ? 1 : gsgpu_xgmi_get_num_links(adev, peer_adev);
	if (num_links < 0) {
		DRM_ERROR("gsgpu: failed to get xgmi num links between node %d and %d. ret = %d\n",
			adev->gmc.xgmi.physical_node_id,
			peer_adev->gmc.xgmi.physical_node_id, num_links);
		num_links = 0;
	}

	/* Aldebaran xGMI DPM is defeatured so assume x16 x 25Gbps for bandwidth. */
	return (num_links * 16 * 25000)/BITS_PER_BYTE;
}

int gsgpu_lgkcd_get_pcie_bandwidth_mbytes(struct gsgpu_device *adev, bool is_min)
{
	int num_lanes_shift = (is_min ? ffs(adev->pm.pcie_mlw_mask) :
							fls(adev->pm.pcie_mlw_mask)) - 1;
	int gen_speed_shift = (is_min ? ffs(adev->pm.pcie_gen_mask &
						CAIL_PCIE_LINK_SPEED_SUPPORT_MASK) :
					fls(adev->pm.pcie_gen_mask &
						CAIL_PCIE_LINK_SPEED_SUPPORT_MASK)) - 1;
	uint32_t num_lanes_mask = 1 << num_lanes_shift;
	uint32_t gen_speed_mask = 1 << gen_speed_shift;
	int num_lanes_factor = 0, gen_speed_mbits_factor = 0;

	switch (num_lanes_mask) {
	case CAIL_PCIE_LINK_WIDTH_SUPPORT_X1:
		num_lanes_factor = 1;
		break;
	case CAIL_PCIE_LINK_WIDTH_SUPPORT_X2:
		num_lanes_factor = 2;
		break;
	case CAIL_PCIE_LINK_WIDTH_SUPPORT_X4:
		num_lanes_factor = 4;
		break;
	case CAIL_PCIE_LINK_WIDTH_SUPPORT_X8:
		num_lanes_factor = 8;
		break;
	case CAIL_PCIE_LINK_WIDTH_SUPPORT_X12:
		num_lanes_factor = 12;
		break;
	case CAIL_PCIE_LINK_WIDTH_SUPPORT_X16:
		num_lanes_factor = 16;
		break;
	case CAIL_PCIE_LINK_WIDTH_SUPPORT_X32:
		num_lanes_factor = 32;
		break;
	}

	switch (gen_speed_mask) {
	case CAIL_PCIE_LINK_SPEED_SUPPORT_GEN1:
		gen_speed_mbits_factor = 2500;
		break;
	case CAIL_PCIE_LINK_SPEED_SUPPORT_GEN2:
		gen_speed_mbits_factor = 5000;
		break;
	case CAIL_PCIE_LINK_SPEED_SUPPORT_GEN3:
		gen_speed_mbits_factor = 8000;
		break;
	case CAIL_PCIE_LINK_SPEED_SUPPORT_GEN4:
		gen_speed_mbits_factor = 16000;
		break;
	case CAIL_PCIE_LINK_SPEED_SUPPORT_GEN5:
		gen_speed_mbits_factor = 32000;
		break;
	}

	return (num_lanes_factor * gen_speed_mbits_factor)/BITS_PER_BYTE;
}

int gsgpu_lgkcd_submit_ib(struct gsgpu_device *adev,
				enum kgd_engine_type engine,
				uint32_t vmid, uint64_t gpu_addr,
				uint32_t *ib_cmd, uint32_t ib_len)
{
	struct gsgpu_job *job;
	struct gsgpu_ib *ib;
	struct gsgpu_ring *ring;
	struct dma_fence *f = NULL;
	int ret;

	switch (engine) {
	case KGD_ENGINE_MEC1:
		ring = &adev->gfx.compute_ring[0];
		break;
	case KGD_ENGINE_SDMA1:
		ring = &adev->sdma.instance[0].ring;
		break;
	case KGD_ENGINE_SDMA2:
		ring = &adev->sdma.instance[1].ring;
		break;
	default:
		pr_err("Invalid engine in IB submission: %d\n", engine);
		ret = -EINVAL;
		goto err;
	}

	ret = gsgpu_job_alloc(adev, NULL, NULL, NULL, 1, &job);
	if (ret)
		goto err;

	ib = &job->ibs[0];
	memset(ib, 0, sizeof(struct gsgpu_ib));

	ib->gpu_addr = gpu_addr;
	ib->ptr = ib_cmd;
	ib->length_dw = ib_len;
	/* This works for NO_HWS. TODO: need to handle without knowing VMID */
	job->vmid = vmid;
	job->num_ibs = 1;

	ret = gsgpu_ib_schedule(ring, 1, ib, job, &f);

	if (ret) {
		DRM_ERROR("gsgpu: failed to schedule IB.\n");
		goto err_ib_sched;
	}

	/* Drop the initial kref_init count (see drm_sched_main as example) */
	dma_fence_put(f);
	ret = dma_fence_wait(f, false);

err_ib_sched:
	gsgpu_job_free(job);
err:
	return ret;
}

void gsgpu_lgkcd_set_compute_idle(struct gsgpu_device *adev, bool idle)
{
	/* Temporary workaround to fix issues observed in some
	 * compute applications when GFXOFF is enabled on GFX11.
	 */
	if (IP_VERSION_MAJ(adev->ip_versions[GC_HWIP][0]) == 11) {
		pr_debug("GFXOFF is %s\n", idle ? "enabled" : "disabled");
		gsgpu_gfx_off_ctrl(adev, idle);
	}
	gsgpu_dpm_switch_power_profile(adev,
					PP_SMC_POWER_PROFILE_COMPUTE,
					!idle);
}

bool gsgpu_lgkcd_is_kcd_vmid(struct gsgpu_device *adev, u32 vmid)
{
	if (adev->kcd.dev)
		return vmid >= adev->vm_manager.first_kcd_vmid;

	return false;
}

int gsgpu_lgkcd_flush_gpu_tlb_vmid(struct gsgpu_device *adev,
				     uint16_t vmid)
{
	if (adev->family == GSGPU_FAMILY_AI) {
		int i;

		for_each_set_bit(i, adev->vmhubs_mask, GSGPU_MAX_VMHUBS)
			gsgpu_gmc_flush_gpu_tlb(adev, vmid, i, 0);
	} else {
		gsgpu_gmc_flush_gpu_tlb(adev, vmid, GSGPU_GFXHUB(0), 0);
	}

	return 0;
}

int gsgpu_lgkcd_flush_gpu_tlb_pasid(struct gsgpu_device *adev,
				      uint16_t pasid,
				      enum TLB_FLUSH_TYPE flush_type,
				      uint32_t inst)
{
	bool all_hub = false;

	if (adev->family == GSGPU_FAMILY_AI ||
	    adev->family == GSGPU_FAMILY_RV)
		all_hub = true;

	return gsgpu_gmc_flush_gpu_tlb_pasid(adev, pasid, flush_type, all_hub, inst);
}

bool gsgpu_lgkcd_have_atomics_support(struct gsgpu_device *adev)
{
	return adev->have_atomics_support;
}

void gsgpu_lgkcd_debug_mem_fence(struct gsgpu_device *adev)
{
	gsgpu_device_flush_hdp(adev, NULL);
}

void gsgpu_lgkcd_ras_poison_consumption_handler(struct gsgpu_device *adev, bool reset)
{
	gsgpu_umc_poison_handler(adev, reset);
}

int gsgpu_lgkcd_send_close_event_drain_irq(struct gsgpu_device *adev,
					uint32_t *payload)
{
	int ret;

	/* Device or IH ring is not ready so bail. */
	ret = gsgpu_ih_wait_on_checkpoint_process_ts(adev, &adev->irq.ih);
	if (ret)
		return ret;

	/* Send payload to fence KCD interrupts */
	gsgpu_lgkcd_interrupt(adev, payload);

	return 0;
}

bool gsgpu_lgkcd_ras_query_utcl2_poison_status(struct gsgpu_device *adev)
{
	if (adev->gfx.ras && adev->gfx.ras->query_utcl2_poison_status)
		return adev->gfx.ras->query_utcl2_poison_status(adev);
	else
		return false;
}

int gsgpu_lgkcd_check_and_lock_kcd(struct gsgpu_device *adev)
{
	return kgd2kcd_check_and_lock_kcd();
}

void gsgpu_lgkcd_unlock_kcd(struct gsgpu_device *adev)
{
	kgd2kcd_unlock_kcd();
}


u64 gsgpu_lgkcd_xcp_memory_size(struct gsgpu_device *adev, int xcp_id)
{
	u64 tmp;
	s8 mem_id = KCD_XCP_MEM_ID(adev, xcp_id);

	if (adev->gmc.num_mem_partitions && xcp_id >= 0 && mem_id >= 0) {
		tmp = adev->gmc.mem_partitions[mem_id].size;
		do_div(tmp, adev->xcp_mgr->num_xcp_per_mem_partition);
		return ALIGN_DOWN(tmp, PAGE_SIZE);
	} else {
		return adev->gmc.real_vram_size;
	}
}

int gsgpu_lgkcd_unmap_hiq(struct gsgpu_device *adev, u32 doorbell_off,
			    u32 inst)
{
	struct gsgpu_kiq *kiq = &adev->gfx.kiq[inst];
	struct gsgpu_ring *kiq_ring = &kiq->ring;
	struct gsgpu_ring_funcs *ring_funcs;
	struct gsgpu_ring *ring;
	int r = 0;

	if (!kiq->pmf || !kiq->pmf->kiq_unmap_queues)
		return -EINVAL;

	ring_funcs = kzalloc(sizeof(*ring_funcs), GFP_KERNEL);
	if (!ring_funcs)
		return -ENOMEM;

	ring = kzalloc(sizeof(*ring), GFP_KERNEL);
	if (!ring) {
		r = -ENOMEM;
		goto free_ring_funcs;
	}

	ring_funcs->type = GSGPU_RING_TYPE_COMPUTE;
	ring->doorbell_index = doorbell_off;
	ring->funcs = ring_funcs;

	spin_lock(&kiq->ring_lock);

	if (gsgpu_ring_alloc(kiq_ring, kiq->pmf->unmap_queues_size)) {
		spin_unlock(&kiq->ring_lock);
		r = -ENOMEM;
		goto free_ring;
	}

	kiq->pmf->kiq_unmap_queues(kiq_ring, ring, RESET_QUEUES, 0, 0);

	if (kiq_ring->sched.ready && !adev->job_hang)
		r = gsgpu_ring_test_helper(kiq_ring);

	spin_unlock(&kiq->ring_lock);

free_ring:
	kfree(ring);

free_ring_funcs:
	kfree(ring_funcs);

	return r;
}

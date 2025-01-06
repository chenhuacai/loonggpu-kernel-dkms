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

#include "gsgpu.h"
#include "gsgpu_gfx.h"
#include "gsgpu_shared.h"
#include <linux/module.h>
#include <linux/dma-buf.h>
#include <uapi/linux/kcd_ioctl.h>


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
	if (!kcd_initialized)
		return;

	adev->kcd.dev = kgd2kcd_probe(adev, false);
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
	/* TODO */
	*aperture_base = 0;
	*aperture_size = 0;
	*start_offset = 0;
}

static void gsgpu_lgkcd_reset_work(struct work_struct *work)
{
	struct gsgpu_device *adev = container_of(work, struct gsgpu_device,
						  kcd.reset_work);

	gsgpu_device_gpu_recover(adev, NULL, false);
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
					  GSGPU_VA_HOLE_START),
			.drm_render_minor = adev->ddev->render->index,
			.sdma_doorbell_idx = 0, /* TODO */
			.enable_mes = true,
		};

		/* this is going to have a few of the MSBs set that we need to
		 * clear
		 */
		bitmap_complement(gpu_resources.cp_queue_bitmap,
				  adev->gfx.mec.queue_bitmap,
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
		/* TODO */
		// if (adev->asic_type >= CHIP_VEGA10) {
		// 	gpu_resources.non_cp_doorbells_start =
		// 			adev->doorbell_index.first_non_cp;
		// 	gpu_resources.non_cp_doorbells_end =
		// 			adev->doorbell_index.last_non_cp;
		// }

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
	gsgpu_device_gpu_recover(adev, NULL, false);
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
	/* TODO */
	return -EINVAL;
}

void gsgpu_lgkcd_free_gws(struct gsgpu_device *adev, void *mem_obj)
{
	/* TODO */
}

uint32_t gsgpu_lgkcd_get_fw_version(struct gsgpu_device *adev,
				      enum kgd_engine_type type)
{
	switch (type) {
	case KGD_ENGINE_MEC1:
		return adev->gfx.cp_fw_version;

	case KGD_ENGINE_SDMA1:
		return adev->xdma.instance[0].fw_version;

	default:
		return 0;
	}

	return 0;
}

void gsgpu_lgkcd_get_local_mem_info(struct gsgpu_device *adev,
				      struct kcd_local_mem_info *mem_info,
				      void *xcp)
{
	memset(mem_info, 0, sizeof(*mem_info));

	mem_info->local_mem_size_public = adev->gmc.visible_vram_size;
	mem_info->local_mem_size_private = adev->gmc.real_vram_size -
					adev->gmc.visible_vram_size;

	mem_info->vram_width = adev->gmc.vram_width;

	pr_debug("Address base: %pap public 0x%llx private 0x%llx\n",
			&adev->gmc.aper_base,
			mem_info->local_mem_size_public,
			mem_info->local_mem_size_private);

	/* TODO */
	mem_info->mem_clk_max = 2400;
}

uint64_t gsgpu_lgkcd_get_gpu_clock_counter(struct gsgpu_device *adev)
{
	if (adev->gfx.funcs->get_gpu_clock_counter)
		return adev->gfx.funcs->get_gpu_clock_counter(adev);
	return 0;
}

uint32_t gsgpu_lgkcd_get_max_engine_clock_in_mhz(struct gsgpu_device *adev)
{
	/* TODO */
	return 600;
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
		*xcp_id = 0;

out_put:
	dma_buf_put(dma_buf);
	return r;
}

uint8_t gsgpu_lgkcd_get_xgmi_hops_count(struct gsgpu_device *dst,
					  struct gsgpu_device *src)
{
	return 0;
}

int gsgpu_lgkcd_get_xgmi_bandwidth_mbytes(struct gsgpu_device *dst,
					    struct gsgpu_device *src,
					    bool is_min)
{
	return 0;
}

int gsgpu_lgkcd_get_pcie_bandwidth_mbytes(struct gsgpu_device *adev, bool is_min)
{
	int num_lanes_factor = 0, gen_speed_mbits_factor = 0;

	num_lanes_factor = 16; /* PCIE x16 */
	gen_speed_mbits_factor = 8000; /* PCIE 3.0 */

	return (num_lanes_factor * gen_speed_mbits_factor)/BITS_PER_BYTE;
}

int gsgpu_lgkcd_submit_ib(struct gsgpu_device *adev,
				enum kgd_engine_type engine,
				uint32_t vmid, uint64_t gpu_addr,
				uint32_t *ib_cmd, uint32_t ib_len)
{
	/* TODO */
	return 0;
}

void gsgpu_lgkcd_set_compute_idle(struct gsgpu_device *adev, bool idle)
{
	/* TODO */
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
	mb();
	gsgpu_gmc_flush_gpu_tlb(adev, vmid);
	return 0;
}

int gsgpu_lgkcd_flush_gpu_tlb_pasid(struct gsgpu_device *adev,
				      uint16_t pasid,
				      enum TLB_FLUSH_TYPE flush_type,
				      uint32_t inst)
{
	mb();
	/* TODO */
	gsgpu_gmc_flush_gpu_tlb(adev, 4);
	gsgpu_gmc_flush_gpu_tlb(adev, 5);
	gsgpu_gmc_flush_gpu_tlb(adev, 6);
	gsgpu_gmc_flush_gpu_tlb(adev, 7);
	return 0;
}

bool gsgpu_lgkcd_have_atomics_support(struct gsgpu_device *adev)
{
	return false;
}

void gsgpu_lgkcd_debug_mem_fence(struct gsgpu_device *adev)
{
}

void gsgpu_lgkcd_ras_poison_consumption_handler(struct gsgpu_device *adev, bool reset)
{
}

int gsgpu_lgkcd_send_close_event_drain_irq(struct gsgpu_device *adev,
					uint32_t *payload)
{
	/* Send payload to fence KCD interrupts */
	gsgpu_lgkcd_interrupt(adev, payload);

	return 0;
}

bool gsgpu_lgkcd_ras_query_utcl2_poison_status(struct gsgpu_device *adev)
{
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
	return adev->gmc.real_vram_size;
}

int gsgpu_lgkcd_unmap_hiq(struct gsgpu_device *adev, u32 doorbell_off,
			    u32 inst)
{
	return 0;
}

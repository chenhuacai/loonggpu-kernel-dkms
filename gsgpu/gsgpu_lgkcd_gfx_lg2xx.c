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

#include "gsgpu.h"
#include "gsgpu_lgkcd.h"
#include "gsgpu_gfx.h"

static void lock_srbm(struct gsgpu_device *adev, uint32_t mec, uint32_t pipe,
			uint32_t queue, uint32_t vmid)
{
	mutex_lock(&adev->srbm_mutex);
}

static void unlock_srbm(struct gsgpu_device *adev)
{
	mutex_unlock(&adev->srbm_mutex);
}
/*
static void acquire_queue(struct gsgpu_device *adev, uint32_t pipe_id,
				uint32_t queue_id)
{
	lock_srbm(adev, 0, 0, 0, 0);
}

static void release_queue(struct gsgpu_device *adev)
{
	unlock_srbm(adev);
}
*/
static void kgd_program_sh_mem_settings(struct gsgpu_device *adev, uint32_t vmid,
					uint32_t sh_mem_config,
					uint32_t sh_mem_ape1_base,
					uint32_t sh_mem_ape1_limit,
					uint32_t sh_mem_bases, uint32_t inst)
{
	lock_srbm(adev, 0, 0, 0, vmid);

	unlock_srbm(adev);
}

static int kgd_set_pasid_vmid_mapping(struct gsgpu_device *adev, u32 pasid,
					unsigned int vmid, uint32_t inst)
{
	return 0;
}

static int kgd_init_interrupts(struct gsgpu_device *adev, uint32_t pipe_id,
				uint32_t inst)
{
	lock_srbm(adev, 0, 0, 0, 0);

	unlock_srbm(adev);

	return 0;
}

static inline uint32_t get_sdma_rlc_reg_offset(void *m)
{
	uint32_t retval;

	return retval;
}

static inline struct cik_mqd *get_mqd(void *mqd)
{
	return (struct cik_mqd *)mqd;
}

static inline void *get_sdma_mqd(void *mqd)
{
	return mqd;
}

static int kgd_hqd_load(struct gsgpu_device *adev, void *mqd,
			uint32_t pipe_id, uint32_t queue_id,
			uint32_t __user *wptr, uint32_t wptr_shift,
			uint32_t wptr_mask, struct mm_struct *mm, uint32_t inst)
{
	return 0;
}

static int kgd_hqd_dump(struct gsgpu_device *adev,
			uint32_t pipe_id, uint32_t queue_id,
			uint32_t (**dump)[2], uint32_t *n_regs, uint32_t inst)
{
	return 0;
}

static int kgd_hqd_sdma_load(struct gsgpu_device *adev, void *mqd,
			     uint32_t __user *wptr, struct mm_struct *mm)
{
	return 0;
}

static int kgd_hqd_sdma_dump(struct gsgpu_device *adev,
			     uint32_t engine_id, uint32_t queue_id,
			     uint32_t (**dump)[2], uint32_t *n_regs)
{
	return 0;
}

static bool kgd_hqd_is_occupied(struct gsgpu_device *adev,
				uint64_t queue_address, uint32_t pipe_id,
				uint32_t queue_id, uint32_t inst)
{
	bool retval = false;
	return retval;
}

static bool kgd_hqd_sdma_is_occupied(struct gsgpu_device *adev, void *mqd)
{
	return false;
}

static int kgd_hqd_destroy(struct gsgpu_device *adev, void *mqd,
				enum kcd_preempt_type reset_type,
				unsigned int utimeout, uint32_t pipe_id,
				uint32_t queue_id, uint32_t inst)
{
	return 0;
}

static int kgd_hqd_sdma_destroy(struct gsgpu_device *adev, void *mqd,
				unsigned int utimeout)
{
	return 0;
}

static int kgd_wave_control_execute(struct gsgpu_device *adev,
					uint32_t gfx_index_val,
					uint32_t sq_cmd, uint32_t inst)
{
	return 0;
}

static bool get_atc_vmid_pasid_mapping_info(struct gsgpu_device *adev,
					uint8_t vmid, uint16_t *p_pasid)
{
	return 0;
}

static void set_scratch_backing_va(struct gsgpu_device *adev,
					uint64_t va, uint32_t vmid)
{
	lock_srbm(adev, 0, 0, 0, vmid);
	unlock_srbm(adev);
}

static void set_vm_context_page_table_base(struct gsgpu_device *adev,
			uint32_t vmid, uint64_t page_table_base)
{

}

static uint32_t read_vmid_from_vmfault_reg(struct gsgpu_device *adev)
{
	return 0;
}

const struct kcd2kgd_calls gfx_v7_kcd2kgd = {
	.program_sh_mem_settings = kgd_program_sh_mem_settings,
	.set_pasid_vmid_mapping = kgd_set_pasid_vmid_mapping,
	.init_interrupts = kgd_init_interrupts,
	.hqd_load = kgd_hqd_load,
	.hqd_sdma_load = kgd_hqd_sdma_load,
	.hqd_dump = kgd_hqd_dump,
	.hqd_sdma_dump = kgd_hqd_sdma_dump,
	.hqd_is_occupied = kgd_hqd_is_occupied,
	.hqd_sdma_is_occupied = kgd_hqd_sdma_is_occupied,
	.hqd_destroy = kgd_hqd_destroy,
	.hqd_sdma_destroy = kgd_hqd_sdma_destroy,
	.wave_control_execute = kgd_wave_control_execute,
	.get_atc_vmid_pasid_mapping_info = get_atc_vmid_pasid_mapping_info,
	.set_scratch_backing_va = set_scratch_backing_va,
	.set_vm_context_page_table_base = set_vm_context_page_table_base,
	.read_vmid_from_vmfault_reg = read_vmid_from_vmfault_reg,
};

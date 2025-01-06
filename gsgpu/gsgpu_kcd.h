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

/* gsgpu_lgkcd.h defines the private interface between gsgpu and lgkcd. */

#ifndef GSGPU_LGKCD_H_INCLUDED
#define GSGPU_LGKCD_H_INCLUDED

#include <linux/list.h>
#include <linux/types.h>
#include <linux/mm.h>
#include <linux/kthread.h>
#include <linux/workqueue.h>
#include <linux/mmu_notifier.h>
#include <linux/memremap.h>
#include <kgd_kcd_interface.h>
#include "gsgpu_sync.h"
#include "gsgpu_vm.h"
#include "gsgpu_xcp.h"

extern uint64_t gsgpu_lgkcd_total_mem_size;

enum TLB_FLUSH_TYPE {
	TLB_FLUSH_LEGACY = 0,
	TLB_FLUSH_LIGHTWEIGHT,
	TLB_FLUSH_HEAVYWEIGHT
};

struct gsgpu_device;

enum kcd_mem_attachment_type {
	KCD_MEM_ATT_SHARED,	/* Share kgd_mem->bo or another attachment's */
	KCD_MEM_ATT_USERPTR,	/* SG bo to DMA map pages from a userptr bo */
	KCD_MEM_ATT_DMABUF,	/* DMAbuf to DMA map TTM BOs */
	KCD_MEM_ATT_SG		/* Tag to DMA map SG BOs */
};

struct kcd_mem_attachment {
	struct list_head list;
	enum kcd_mem_attachment_type type;
	bool is_mapped;
	struct gsgpu_bo_va *bo_va;
	struct gsgpu_device *adev;
	uint64_t va;
	uint64_t pte_flags;
};

struct kgd_mem {
	struct mutex lock;
	struct gsgpu_bo *bo;
	struct dma_buf *dmabuf;
	struct hmm_range *range;
	struct list_head attachments;
	/* protected by lgkcd_process_info.lock */
	struct list_head validate_list;
	uint32_t domain;
	unsigned int mapped_to_gpu_memory;
	uint64_t va;

	uint32_t alloc_flags;

	uint32_t invalid;
	struct lgkcd_process_info *process_info;

	struct gsgpu_sync sync;

	bool aql_queue;
	bool is_imported;
};

/* KCD Memory Eviction */
struct gsgpu_lgkcd_fence {
	struct dma_fence base;
	struct mm_struct *mm;
	spinlock_t lock;
	char timeline_name[TASK_COMM_LEN];
	struct svm_range_bo *svm_bo;
};

struct gsgpu_kcd_dev {
	struct kcd_dev *dev;
	int64_t vram_used[MAX_XCP];
	uint64_t vram_used_aligned[MAX_XCP];
	bool init_complete;
	struct work_struct reset_work;

	/* HMM page migration MEMORY_DEVICE_PRIVATE mapping */
	struct dev_pagemap pgmap;
};

enum kgd_engine_type {
	KGD_ENGINE_PFP = 1,
	KGD_ENGINE_ME,
	KGD_ENGINE_CE,
	KGD_ENGINE_MEC1,
	KGD_ENGINE_MEC2,
	KGD_ENGINE_RLC,
	KGD_ENGINE_SDMA1,
	KGD_ENGINE_SDMA2,
	KGD_ENGINE_MAX
};


struct lgkcd_process_info {
	/* List head of all VMs that belong to a KCD process */
	struct list_head vm_list_head;
	/* List head for all KCD BOs that belong to a KCD process. */
	struct list_head kcd_bo_list;
	/* List of userptr BOs that are valid or invalid */
	struct list_head userptr_valid_list;
	struct list_head userptr_inval_list;
	/* Lock to protect kcd_bo_list */
	struct mutex lock;

	/* Number of VMs */
	unsigned int n_vms;
	/* Eviction Fence */
	struct gsgpu_lgkcd_fence *eviction_fence;

	/* MMU-notifier related fields */
	struct mutex notifier_lock;
	uint32_t evicted_bos;
	struct delayed_work restore_userptr_work;
	struct pid *pid;
	bool block_mmu_notifications;
};

int gsgpu_lgkcd_init(void);
void gsgpu_lgkcd_fini(void);

void gsgpu_lgkcd_suspend(struct gsgpu_device *adev, bool run_pm);
int gsgpu_lgkcd_resume(struct gsgpu_device *adev, bool run_pm);
void gsgpu_lgkcd_interrupt(struct gsgpu_device *adev,
			const void *ih_ring_entry);
void gsgpu_lgkcd_device_probe(struct gsgpu_device *adev);
void gsgpu_lgkcd_device_init(struct gsgpu_device *adev);
void gsgpu_lgkcd_device_fini_sw(struct gsgpu_device *adev);
int gsgpu_lgkcd_check_and_lock_kcd(struct gsgpu_device *adev);
void gsgpu_lgkcd_unlock_kcd(struct gsgpu_device *adev);
int gsgpu_lgkcd_submit_ib(struct gsgpu_device *adev,
				enum kgd_engine_type engine,
				uint32_t vmid, uint64_t gpu_addr,
				uint32_t *ib_cmd, uint32_t ib_len);
void gsgpu_lgkcd_set_compute_idle(struct gsgpu_device *adev, bool idle);
bool gsgpu_lgkcd_have_atomics_support(struct gsgpu_device *adev);
int gsgpu_lgkcd_flush_gpu_tlb_vmid(struct gsgpu_device *adev,
				uint16_t vmid);
int gsgpu_lgkcd_flush_gpu_tlb_pasid(struct gsgpu_device *adev,
				uint16_t pasid, enum TLB_FLUSH_TYPE flush_type,
				uint32_t inst);

bool gsgpu_lgkcd_is_kcd_vmid(struct gsgpu_device *adev, u32 vmid);

int gsgpu_lgkcd_pre_reset(struct gsgpu_device *adev);

int gsgpu_lgkcd_post_reset(struct gsgpu_device *adev);

void gsgpu_lgkcd_gpu_reset(struct gsgpu_device *adev);

int gsgpu_queue_mask_bit_to_set_resource_bit(struct gsgpu_device *adev,
					int queue_bit);

struct gsgpu_lgkcd_fence *gsgpu_lgkcd_fence_create(u64 context,
				struct mm_struct *mm,
				struct svm_range_bo *svm_bo);
#if defined(CONFIG_DEBUG_FS)
int kcd_debugfs_kcd_mem_limits(struct seq_file *m, void *data);
#endif
#if IS_ENABLED(CONFIG_HSA_LOONGSON)
bool lgkcd_fence_check_mm(struct dma_fence *f, struct mm_struct *mm);
struct gsgpu_lgkcd_fence *to_gsgpu_lgkcd_fence(struct dma_fence *f);
int gsgpu_lgkcd_remove_fence_on_pt_pd_bos(struct gsgpu_bo *bo);
int gsgpu_lgkcd_evict_userptr(struct mmu_interval_notifier *mni,
				unsigned long cur_seq, struct kgd_mem *mem);
#else
static inline
bool lgkcd_fence_check_mm(struct dma_fence *f, struct mm_struct *mm)
{
	return false;
}

static inline
struct gsgpu_lgkcd_fence *to_gsgpu_lgkcd_fence(struct dma_fence *f)
{
	return NULL;
}

static inline
int gsgpu_lgkcd_remove_fence_on_pt_pd_bos(struct gsgpu_bo *bo)
{
	return 0;
}

static inline
int gsgpu_lgkcd_evict_userptr(struct mmu_interval_notifier *mni,
				unsigned long cur_seq, struct kgd_mem *mem)
{
	return 0;
}
#endif
/* Shared API */
int gsgpu_lgkcd_alloc_gtt_mem(struct gsgpu_device *adev, size_t size,
				void **mem_obj, uint64_t *gpu_addr,
				void **cpu_ptr, bool mqd_gfx9);
void gsgpu_lgkcd_free_gtt_mem(struct gsgpu_device *adev, void *mem_obj);
int gsgpu_lgkcd_alloc_gws(struct gsgpu_device *adev, size_t size,
				void **mem_obj);
void gsgpu_lgkcd_free_gws(struct gsgpu_device *adev, void *mem_obj);
int gsgpu_lgkcd_add_gws_to_process(void *info, void *gws, struct kgd_mem **mem);
int gsgpu_lgkcd_remove_gws_from_process(void *info, void *mem);
uint32_t gsgpu_lgkcd_get_fw_version(struct gsgpu_device *adev,
				      enum kgd_engine_type type);
void gsgpu_lgkcd_get_local_mem_info(struct gsgpu_device *adev,
				      struct kcd_local_mem_info *mem_info,
				      struct gsgpu_xcp *xcp);
uint64_t gsgpu_lgkcd_get_gpu_clock_counter(struct gsgpu_device *adev);

uint32_t gsgpu_lgkcd_get_max_engine_clock_in_mhz(struct gsgpu_device *adev);
void gsgpu_lgkcd_get_cu_info(struct gsgpu_device *adev,
			       struct kcd_cu_info *cu_info);
int gsgpu_lgkcd_get_dmabuf_info(struct gsgpu_device *adev, int dma_buf_fd,
				  struct gsgpu_device **dmabuf_adev,
				  uint64_t *bo_size, void *metadata_buffer,
				  size_t buffer_size, uint32_t *metadata_size,
				  uint32_t *flags, int8_t *xcp_id);
uint8_t gsgpu_lgkcd_get_xgmi_hops_count(struct gsgpu_device *dst,
					  struct gsgpu_device *src);
int gsgpu_lgkcd_get_xgmi_bandwidth_mbytes(struct gsgpu_device *dst,
					    struct gsgpu_device *src,
					    bool is_min);
int gsgpu_lgkcd_get_pcie_bandwidth_mbytes(struct gsgpu_device *adev, bool is_min);
int gsgpu_lgkcd_send_close_event_drain_irq(struct gsgpu_device *adev,
					uint32_t *payload);
int gsgpu_lgkcd_unmap_hiq(struct gsgpu_device *adev, u32 doorbell_off,
				u32 inst);

/* Read user wptr from a specified user address space with page fault
 * disabled. The memory must be pinned and mapped to the hardware when
 * this is called in hqd_load functions, so it should never fault in
 * the first place. This resolves a circular lock dependency involving
 * four locks, including the DQM lock and mmap_lock.
 */
#define read_user_wptr(mmptr, wptr, dst)				\
	({								\
		bool valid = false;					\
		if ((mmptr) && (wptr)) {				\
			pagefault_disable();				\
			if ((mmptr) == current->mm) {			\
				valid = !get_user((dst), (wptr));	\
			} else if (current->flags & PF_KTHREAD) {	\
				kthread_use_mm(mmptr);			\
				valid = !get_user((dst), (wptr));	\
				kthread_unuse_mm(mmptr);		\
			}						\
			pagefault_enable();				\
		}							\
		valid;							\
	})

/* GPUVM API */
#define drm_priv_to_vm(drm_priv)					\
	(&((struct gsgpu_fpriv *)					\
		((struct drm_file *)(drm_priv))->driver_priv)->vm)

int gsgpu_lgkcd_gpuvm_set_vm_pasid(struct gsgpu_device *adev,
				     struct gsgpu_vm *avm, u32 pasid);
int gsgpu_lgkcd_gpuvm_acquire_process_vm(struct gsgpu_device *adev,
					struct gsgpu_vm *avm,
					void **process_info,
					struct dma_fence **ef);
void gsgpu_lgkcd_gpuvm_release_process_vm(struct gsgpu_device *adev,
					void *drm_priv);
uint64_t gsgpu_lgkcd_gpuvm_get_process_page_dir(void *drm_priv);
size_t gsgpu_lgkcd_get_available_memory(struct gsgpu_device *adev,
					uint8_t xcp_id);
int gsgpu_lgkcd_gpuvm_alloc_memory_of_gpu(
		struct gsgpu_device *adev, uint64_t va, uint64_t size,
		void *drm_priv, struct kgd_mem **mem,
		uint64_t *offset, uint32_t flags, bool criu_resume);
int gsgpu_lgkcd_gpuvm_free_memory_of_gpu(
		struct gsgpu_device *adev, struct kgd_mem *mem, void *drm_priv,
		uint64_t *size);
int gsgpu_lgkcd_gpuvm_map_memory_to_gpu(struct gsgpu_device *adev,
					  struct kgd_mem *mem, void *drm_priv);
int gsgpu_lgkcd_gpuvm_unmap_memory_from_gpu(
		struct gsgpu_device *adev, struct kgd_mem *mem, void *drm_priv);
int gsgpu_lgkcd_gpuvm_sync_memory(
		struct gsgpu_device *adev, struct kgd_mem *mem, bool intr);
int gsgpu_lgkcd_gpuvm_map_gtt_bo_to_kernel(struct kgd_mem *mem,
					     void **kptr, uint64_t *size);
void gsgpu_lgkcd_gpuvm_unmap_gtt_bo_from_kernel(struct kgd_mem *mem);

int gsgpu_lgkcd_map_gtt_bo_to_gart(struct gsgpu_device *adev, struct gsgpu_bo *bo);

int gsgpu_lgkcd_gpuvm_restore_process_bos(void *process_info,
					    struct dma_fence **ef);
int gsgpu_lgkcd_gpuvm_get_vm_fault_info(struct gsgpu_device *adev,
					      struct kcd_vm_fault_info *info);
int gsgpu_lgkcd_gpuvm_import_dmabuf(struct gsgpu_device *adev,
				      struct dma_buf *dmabuf,
				      uint64_t va, void *drm_priv,
				      struct kgd_mem **mem, uint64_t *size,
				      uint64_t *mmap_offset);
int gsgpu_lgkcd_gpuvm_export_dmabuf(struct kgd_mem *mem,
				      struct dma_buf **dmabuf);
void gsgpu_lgkcd_debug_mem_fence(struct gsgpu_device *adev);
int gsgpu_lgkcd_get_tile_config(struct gsgpu_device *adev,
				struct tile_config *config);
void gsgpu_lgkcd_ras_poison_consumption_handler(struct gsgpu_device *adev,
				bool reset);
bool gsgpu_lgkcd_bo_mapped_to_dev(struct gsgpu_device *adev, struct kgd_mem *mem);
void gsgpu_lgkcd_block_mmu_notifications(void *p);
int gsgpu_lgkcd_criu_resume(void *p);
bool gsgpu_lgkcd_ras_query_utcl2_poison_status(struct gsgpu_device *adev);
int gsgpu_lgkcd_reserve_mem_limit(struct gsgpu_device *adev,
		uint64_t size, u32 alloc_flag, int8_t xcp_id);
void gsgpu_lgkcd_unreserve_mem_limit(struct gsgpu_device *adev,
		uint64_t size, u32 alloc_flag, int8_t xcp_id);

u64 gsgpu_lgkcd_xcp_memory_size(struct gsgpu_device *adev, int xcp_id);

#define KCD_XCP_MEM_ID(adev, xcp_id) \
		((adev)->xcp_mgr && (xcp_id) >= 0 ?\
		(adev)->xcp_mgr->xcp[(xcp_id)].mem_id : -1)

#define KCD_XCP_MEMORY_SIZE(adev, xcp_id) gsgpu_lgkcd_xcp_memory_size((adev), (xcp_id))


#if IS_ENABLED(CONFIG_HSA_LOONGSON)
void gsgpu_lgkcd_gpuvm_init_mem_limits(void);
void gsgpu_lgkcd_gpuvm_destroy_cb(struct gsgpu_device *adev,
				struct gsgpu_vm *vm);

/**
 * @gsgpu_lgkcd_release_notify() - Notify KCD when GEM object is released
 *
 * Allows KCD to release its resources associated with the GEM object.
 */
void gsgpu_lgkcd_release_notify(struct gsgpu_bo *bo);
void gsgpu_lgkcd_reserve_system_mem(uint64_t size);
#else
static inline
void gsgpu_lgkcd_gpuvm_init_mem_limits(void)
{
}

static inline
void gsgpu_lgkcd_gpuvm_destroy_cb(struct gsgpu_device *adev,
					struct gsgpu_vm *vm)
{
}

static inline
void gsgpu_lgkcd_release_notify(struct gsgpu_bo *bo)
{
}
#endif

#if IS_ENABLED(CONFIG_HSA_LOONGSON_SVM)
int kgd2kcd_init_zone_device(struct gsgpu_device *adev);
#else
static inline
int kgd2kcd_init_zone_device(struct gsgpu_device *adev)
{
	return 0;
}
#endif

/* KGD2KCD callbacks */
int kgd2kcd_quiesce_mm(struct mm_struct *mm, uint32_t trigger);
int kgd2kcd_resume_mm(struct mm_struct *mm);
int kgd2kcd_schedule_evict_and_restore_process(struct mm_struct *mm,
						struct dma_fence *fence);
#if IS_ENABLED(CONFIG_HSA_LOONGSON)
int kgd2kcd_init(void);
void kgd2kcd_exit(void);
struct kcd_dev *kgd2kcd_probe(struct gsgpu_device *adev, bool vf);
bool kgd2kcd_device_init(struct kcd_dev *kcd,
			 const struct kgd2kcd_shared_resources *gpu_resources);
void kgd2kcd_device_exit(struct kcd_dev *kcd);
void kgd2kcd_suspend(struct kcd_dev *kcd, bool run_pm);
int kgd2kcd_resume(struct kcd_dev *kcd, bool run_pm);
int kgd2kcd_pre_reset(struct kcd_dev *kcd);
int kgd2kcd_post_reset(struct kcd_dev *kcd);
void kgd2kcd_interrupt(struct kcd_dev *kcd, const void *ih_ring_entry);
void kgd2kcd_set_sram_ecc_flag(struct kcd_dev *kcd);
void kgd2kcd_smi_event_throttle(struct kcd_dev *kcd, uint64_t throttle_bitmask);
int kgd2kcd_check_and_lock_kcd(void);
void kgd2kcd_unlock_kcd(void);
#else
static inline int kgd2kcd_init(void)
{
	return -ENOENT;
}

static inline void kgd2kcd_exit(void)
{
}

static inline
struct kcd_dev *kgd2kcd_probe(struct gsgpu_device *adev, bool vf)
{
	return NULL;
}

static inline
bool kgd2kcd_device_init(struct kcd_dev *kcd,
				const struct kgd2kcd_shared_resources *gpu_resources)
{
	return false;
}

static inline void kgd2kcd_device_exit(struct kcd_dev *kcd)
{
}

static inline void kgd2kcd_suspend(struct kcd_dev *kcd, bool run_pm)
{
}

static inline int kgd2kcd_resume(struct kcd_dev *kcd, bool run_pm)
{
	return 0;
}

static inline int kgd2kcd_pre_reset(struct kcd_dev *kcd)
{
	return 0;
}

static inline int kgd2kcd_post_reset(struct kcd_dev *kcd)
{
	return 0;
}

static inline
void kgd2kcd_interrupt(struct kcd_dev *kcd, const void *ih_ring_entry)
{
}

static inline
void kgd2kcd_set_sram_ecc_flag(struct kcd_dev *kcd)
{
}

static inline
void kgd2kcd_smi_event_throttle(struct kcd_dev *kcd, uint64_t throttle_bitmask)
{
}

static inline int kgd2kcd_check_and_lock_kcd(void)
{
	return 0;
}

static inline void kgd2kcd_unlock_kcd(void)
{
}
#endif
#endif /* GSGPU_LGKCD_H_INCLUDED */

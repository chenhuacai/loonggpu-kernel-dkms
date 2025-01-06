/*
 * Copyright 2021 Advanced Micro Devices, Inc.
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
 *
 */

#include <linux/printk.h>
#include <linux/slab.h>
#include <linux/uaccess.h>
#include "kcd_priv.h"
#include "kcd_mqd_manager.h"
#include "gsgpu_lgkcd.h"

struct lg2xx_compute_mqd {
	uint32_t cmd32;
	uint32_t base_addr_lo;
	uint32_t base_addr_hi;
	uint32_t rd_ptr_lo;
	uint32_t rd_ptr_hi;
	uint32_t wr_ptr_lo;
	uint32_t wr_ptr_hi;
	uint32_t length;
	uint32_t status;
	uint32_t domain_id;
};

struct lg2xx_sdma_mqd {
};

static inline struct lg2xx_compute_mqd *get_mqd(void *mqd)
{
	return (struct lg2xx_compute_mqd *)mqd;
}

static inline struct lg2xx_sdma_mqd *get_sdma_mqd(void *mqd)
{
	return (struct lg2xx_sdma_mqd *)mqd;
}

static struct kcd_mem_obj *allocate_mqd(struct kcd_node *node,
		struct queue_properties *q)
{
	struct kcd_mem_obj *mqd_mem_obj;
	int size = sizeof(struct lg2xx_compute_mqd);

	if (kcd_gtt_sa_allocate(node, size, &mqd_mem_obj))
		return NULL;

	return mqd_mem_obj;
}

static void init_mqd(struct mqd_manager *mm, void **mqd,
			struct kcd_mem_obj *mqd_mem_obj, uint64_t *gart_addr,
			struct queue_properties *q)
{
	uint64_t addr;
	struct lg2xx_compute_mqd *m;
	int size;

	m = (struct lg2xx_compute_mqd *) mqd_mem_obj->cpu_ptr;
	addr = mqd_mem_obj->gpu_addr;

	size = sizeof(struct lg2xx_compute_mqd);

	memset(m, 0, size);

	/* Init mqd ... */
	m->cmd32 = LG2XX_SCMD32(LG2XX_SCMD32_OP_MAP_QUEUE, 0);

	*mqd = m;
	if (gart_addr)
		*gart_addr = addr;
	mm->update_mqd(mm, m, q, NULL);
}

static int load_mqd(struct mqd_manager *mm, void *mqd,
			uint32_t pipe_id, uint32_t queue_id,
			struct queue_properties *p, struct mm_struct *mms)
{
	int r = 0;
	/* AQL write pointer counts in 64B packets, PM4/CP counts in dwords. */
	uint32_t wptr_shift = (p->format == KCD_QUEUE_FORMAT_AQL ? 4 : 0);

	r = mm->dev->kcd2kgd->hqd_load(mm->dev->adev, mqd, pipe_id, queue_id,
					  (uint32_t __user *)p->write_ptr,
					  wptr_shift, 0, mms);
	return r;
}

static void update_mqd(struct mqd_manager *mm, void *mqd,
		       struct queue_properties *q,
		       struct mqd_update_info *minfo)
{
	struct lg2xx_compute_mqd *m;

	m = get_mqd(mqd);

	/* update mqd ... */
	m->length = q->queue_size / 4;
	m->base_addr_lo	= lower_32_bits((uint64_t)q->queue_address >> 8);
	m->base_addr_hi	= upper_32_bits((uint64_t)q->queue_address >> 8);
	m->rd_ptr_lo = lower_32_bits((uint64_t)q->read_ptr);
	m->rd_ptr_hi = upper_32_bits((uint64_t)q->read_ptr);
	m->wr_ptr_lo = lower_32_bits((uint64_t)q->write_ptr);
	m->wr_ptr_hi = upper_32_bits((uint64_t)q->write_ptr);
	m->domain_id = q->vmid;
	m->status = q->is_active = QUEUE_IS_ACTIVE(*q);
}

static int get_wave_state(struct mqd_manager *mm, void *mqd,
			  struct queue_properties *q,
			  void __user *ctl_stack,
			  u32 *ctl_stack_used_size,
			  u32 *save_area_used_size)
{
	struct kcd_context_save_area_header header;

	/* TODO: lg2xx firmware doesn't support context save and restore, so
	 * set default here to user.
	 * */
	header.wave_state.control_stack_size = 0;
	header.wave_state.wave_state_size = 0;

	header.wave_state.wave_state_offset = q->ctl_stack_size;
	header.wave_state.control_stack_offset = q->ctl_stack_size;

	if (copy_to_user(ctl_stack, &header, sizeof(header.wave_state)))
		return -EFAULT;

	return 0;
}

static void checkpoint_mqd(struct mqd_manager *mm, void *mqd, void *mqd_dst, void *ctl_stack_dst)
{
	struct lg2xx_compute_mqd *m;

	m = get_mqd(mqd);

	memcpy(mqd_dst, m, sizeof(struct lg2xx_compute_mqd));
}

static void restore_mqd(struct mqd_manager *mm, void **mqd,
			struct kcd_mem_obj *mqd_mem_obj, uint64_t *gart_addr,
			struct queue_properties *qp,
			const void *mqd_src,
			const void *ctl_stack_src, const u32 ctl_stack_size)
{
	uint64_t addr;
	struct lg2xx_compute_mqd *m;

	m = (struct lg2xx_compute_mqd *) mqd_mem_obj->cpu_ptr;
	addr = mqd_mem_obj->gpu_addr;

	memcpy(m, mqd_src, sizeof(*m));

	*mqd = m;
	if (gart_addr)
		*gart_addr = addr;

	qp->is_active = 0;
}


static void init_mqd_hiq(struct mqd_manager *mm, void **mqd,
			struct kcd_mem_obj *mqd_mem_obj, uint64_t *gart_addr,
			struct queue_properties *q)
{
	struct lg2xx_compute_mqd *m;

	init_mqd(mm, mqd, mqd_mem_obj, gart_addr, q);

	m = get_mqd(*mqd);

}

static int destroy_hiq_mqd(struct mqd_manager *mm, void *mqd,
			enum kcd_preempt_type type, unsigned int timeout,
			uint32_t pipe_id, uint32_t queue_id)
{
	int err;
	struct lg2xx_compute_mqd *m;

	m = get_mqd(mqd);

	err = gsgpu_lgkcd_unmap_hiq(mm->dev->adev);
	if (err)
		pr_debug("Destroy HIQ MQD failed: %d\n", err);

	return err;
}

static void init_mqd_sdma(struct mqd_manager *mm, void **mqd,
		struct kcd_mem_obj *mqd_mem_obj, uint64_t *gart_addr,
		struct queue_properties *q)
{
	struct lg2xx_sdma_mqd *m;
	int size;

	m = (struct lg2xx_sdma_mqd *) mqd_mem_obj->cpu_ptr;

	if (mm->dev->kcd->shared_resources.enable_mes)
		size = PAGE_SIZE;
	else
		size = sizeof(struct lg2xx_sdma_mqd);

	memset(m, 0, size);
	*mqd = m;
	if (gart_addr)
		*gart_addr = mqd_mem_obj->gpu_addr;

	mm->update_mqd(mm, m, q, NULL);
}

#define SDMA_RLC_DUMMY_DEFAULT 0xf

static void update_mqd_sdma(struct mqd_manager *mm, void *mqd,
		struct queue_properties *q,
		struct mqd_update_info *minfo)
{
	struct lg2xx_sdma_mqd *m;

	m = get_sdma_mqd(mqd);

	q->is_active = QUEUE_IS_ACTIVE(*q);
}

#if defined(CONFIG_DEBUG_FS)

static int debugfs_show_mqd(struct seq_file *m, void *data)
{
	seq_hex_dump(m, "    ", DUMP_PREFIX_OFFSET, 32, 4,
		     data, sizeof(struct lg2xx_compute_mqd), false);
	return 0;
}

static int debugfs_show_mqd_sdma(struct seq_file *m, void *data)
{
	seq_hex_dump(m, "    ", DUMP_PREFIX_OFFSET, 32, 4,
		     data, sizeof(struct lg2xx_sdma_mqd), false);
	return 0;
}

#endif

struct mqd_manager *mqd_manager_init_lg2xx(enum KCD_MQD_TYPE type,
		struct kcd_node *dev)
{
	struct mqd_manager *mqd;

	if (WARN_ON(type >= KCD_MQD_TYPE_MAX))
		return NULL;

	mqd = kzalloc(sizeof(*mqd), GFP_KERNEL);
	if (!mqd)
		return NULL;

	mqd->dev = dev;

	switch (type) {
	case KCD_MQD_TYPE_CP:
		pr_debug("%s@%i\n", __func__, __LINE__);
		mqd->allocate_mqd = allocate_mqd;
		mqd->init_mqd = init_mqd;
		mqd->free_mqd = kcd_free_mqd_cp;
		mqd->load_mqd = load_mqd;
		mqd->update_mqd = update_mqd;
		mqd->destroy_mqd = kcd_destroy_mqd_cp;
		mqd->is_occupied = kcd_is_occupied_cp;
		mqd->mqd_size = sizeof(struct lg2xx_compute_mqd);
		mqd->get_wave_state = get_wave_state;
		mqd->mqd_stride = kcd_mqd_stride;
		mqd->checkpoint_mqd = checkpoint_mqd;
		mqd->restore_mqd = restore_mqd;
#if defined(CONFIG_DEBUG_FS)
		mqd->debugfs_show_mqd = debugfs_show_mqd;
#endif
		pr_debug("%s@%i\n", __func__, __LINE__);
		break;
	case KCD_MQD_TYPE_HIQ:
		pr_debug("%s@%i\n", __func__, __LINE__);
		mqd->allocate_mqd = allocate_hiq_mqd;
		mqd->init_mqd = init_mqd_hiq;
		mqd->free_mqd = free_mqd_hiq_sdma;
		mqd->load_mqd = kcd_hiq_load_mqd_kiq;
		mqd->update_mqd = update_mqd;
		mqd->destroy_mqd = destroy_hiq_mqd;
		mqd->is_occupied = kcd_is_occupied_cp;
		mqd->mqd_size = sizeof(struct lg2xx_compute_mqd);
		mqd->mqd_stride = kcd_mqd_stride;
#if defined(CONFIG_DEBUG_FS)
		mqd->debugfs_show_mqd = debugfs_show_mqd;
#endif
		pr_debug("%s@%i\n", __func__, __LINE__);
		break;
	case KCD_MQD_TYPE_DIQ:
		mqd->allocate_mqd = allocate_mqd;
		mqd->init_mqd = init_mqd_hiq;
		mqd->free_mqd = kcd_free_mqd_cp;
		mqd->load_mqd = load_mqd;
		mqd->update_mqd = update_mqd;
		mqd->destroy_mqd = kcd_destroy_mqd_cp;
		mqd->is_occupied = kcd_is_occupied_cp;
		mqd->mqd_size = sizeof(struct lg2xx_compute_mqd);
#if defined(CONFIG_DEBUG_FS)
		mqd->debugfs_show_mqd = debugfs_show_mqd;
#endif
		break;
	case KCD_MQD_TYPE_SDMA:
		pr_debug("%s@%i\n", __func__, __LINE__);
		mqd->allocate_mqd = allocate_sdma_mqd;
		mqd->init_mqd = init_mqd_sdma;
		mqd->free_mqd = free_mqd_hiq_sdma;
		mqd->load_mqd = kcd_load_mqd_sdma;
		mqd->update_mqd = update_mqd_sdma;
		mqd->destroy_mqd = kcd_destroy_mqd_sdma;
		mqd->is_occupied = kcd_is_occupied_sdma;
		mqd->checkpoint_mqd = checkpoint_mqd;
		mqd->restore_mqd = restore_mqd;
		mqd->mqd_size = sizeof(struct lg2xx_sdma_mqd);
		mqd->mqd_stride = kcd_mqd_stride;
#if defined(CONFIG_DEBUG_FS)
		mqd->debugfs_show_mqd = debugfs_show_mqd_sdma;
#endif
		/*
		 * To allocate SDMA MQDs by generic functions
		 * when MES is enabled.
		 */
		if (dev->kcd->shared_resources.enable_mes) {
			mqd->allocate_mqd = allocate_mqd;
			mqd->free_mqd = kcd_free_mqd_cp;
		}
		pr_debug("%s@%i\n", __func__, __LINE__);
		break;
	default:
		kfree(mqd);
		return NULL;
	}

	return mqd;
}

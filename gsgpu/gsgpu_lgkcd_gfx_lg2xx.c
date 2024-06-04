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
#include "../lgkcd/kcd_mqd_manager_lg2xx.h"

#define GSCMD_CPIPE		0x00003

#define CPIPE_BCQ		0x00001		// bind compute
#define CPIPE_CQSZ		0x00002		// compute queue size
#define CPIPE_UBCQ		0x00003		// unbind compute queue

#define CPIPE_KERNEL		(0x0 << 15)

#define GSGPU_CPIPE_CB_WPTR_OFFSET  0x6c
#define GSGPU_CPIPE_CB_RPTR_OFFSET  0x70

static int kgd_hiq_mqd_load(struct gsgpu_device *adev, void *mqd,
			uint32_t pipe_id, uint32_t queue_id)
{
	struct lg2xx_mqd *m = mqd;

	gsgpu_cmd_exec(adev, GSCMD(GSCMD_CPIPE, CPIPE_BCQ) | CPIPE_KERNEL, 
				m->base_addr_lo, m->base_addr_hi);
	gsgpu_cmd_exec(adev, GSCMD(GSCMD_CPIPE, CPIPE_CQSZ), 
				m->length, 0);

	WREG32(GSGPU_CPIPE_CB_WPTR_OFFSET, 0);
	WREG32(GSGPU_CPIPE_CB_RPTR_OFFSET, 0);
	DRM_INFO("load kq base 0x%x%08x size = 0x%x\r\n", m->base_addr_hi,
			m->base_addr_lo, m->length);
	
	return 0;
}

static int kgd_hiq_mqd_destroy(struct gsgpu_device *adev, void *mqd,
			uint32_t pipe_id, uint32_t queue_id)
{
	struct lg2xx_mqd *m = mqd;

	gsgpu_cmd_exec(adev, GSCMD(GSCMD_CPIPE, CPIPE_UBCQ) | CPIPE_KERNEL,
				m->base_addr_lo, m->base_addr_hi);

	WREG32(GSGPU_CPIPE_CB_WPTR_OFFSET, 0);
	WREG32(GSGPU_CPIPE_CB_RPTR_OFFSET, 0);

	return 0;
}

static uint32_t kgd_hiq_get_wptr(struct gsgpu_device *adev)
{
	return RREG32(GSGPU_CPIPE_CB_WPTR_OFFSET);
}

static uint32_t kgd_hiq_get_rptr(struct gsgpu_device *adev)
{
	return RREG32(GSGPU_CPIPE_CB_RPTR_OFFSET);
}

static void kgd_hiq_set_wptr(struct gsgpu_device *adev, uint32_t wptr_offset)
{
	WREG32(GSGPU_CPIPE_CB_WPTR_OFFSET, wptr_offset);
}

const struct kcd2kgd_calls gfx_lg2xx_kcd2kgd = {
	.hiq_mqd_load = kgd_hiq_mqd_load,
	.hiq_mqd_destroy = kgd_hiq_mqd_destroy,
	.hiq_mqd_get_wptr = kgd_hiq_get_wptr,
	.hiq_mqd_get_rptr = kgd_hiq_get_rptr,
	.hiq_mqd_set_wptr = kgd_hiq_set_wptr,
};

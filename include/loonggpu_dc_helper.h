/* SPDX-License-Identifier: GPL-2.0 */
#ifndef __LOONGGPU_DC_HELPER_H__
#define __LOONGGPU_DC_HELPER_H__

#if defined(LG_DRM_ATOMIC_STATE)
#define lg_drm_atomic_state drm_atomic_state
#else
#define lg_drm_atomic_state drm_atomic_commit
#endif

#endif /* __LOONGGPU_DC_HELPER_H__ */

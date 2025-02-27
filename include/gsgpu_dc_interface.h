#ifndef __GSGPU_INTERFACE_H__
#define __GSGPU_INTERFACE_H__

enum dc_interface_type {
	INTERFACE_HDMI,
	INTERFACE_DVO,
	INTERFACE_VGA,
	INTERFACE_DP,
	INTERFACE_EDP
};

struct dc_interface {
	u32 type;
	u32 index;
	bool connected;
};

#include "gsgpu_dc_crtc.h"
int dc_interface_noaudio_init(struct gsgpu_dc_crtc *crtc);
int dc_interface_audio_init(struct gsgpu_dc_crtc *crtc);
int dc_interface_init(struct gsgpu_dc_crtc *crtc);
void dc_interface_suspend(struct gsgpu_dc_crtc *crtc);
int dc_interface_resume(struct gsgpu_dc_crtc *crtc);
bool dc_interface_enable(struct gsgpu_dc_crtc *crtc, bool enable);
void dc_interface_pll_set(struct gsgpu_dc_crtc *crtc, int clock);
void dc_interface_pll_set(struct gsgpu_dc_crtc *crtc, int clock);
void dc_interface_i2c_set(struct gsgpu_dc_crtc *crtc, bool use_gpio_i2c);
#endif /* __GSGPU_HDMI_H__ */

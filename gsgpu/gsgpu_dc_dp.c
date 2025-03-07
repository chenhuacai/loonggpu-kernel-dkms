#include <linux/delay.h>
#include "gsgpu.h"
#include "gsgpu_dc.h"
#include "gsgpu_dc_dp.h"
#include "gsgpu_dc_crtc.h"
#include "gsgpu_dc_reg.h"
#include "gsgpu_helper.h"

void ls2k3000_dp_pll_set(struct gsgpu_dc_crtc *crtc, int intf, int clock)
{
}

bool ls2k3000_dp_enable(struct gsgpu_dc_crtc *crtc, int intf, bool enable)
{
	return true;
}

void ls2k3000_dp_suspend(struct gsgpu_dc_crtc *crtc, int intf)
{
}

int ls2k3000_dp_resume(struct gsgpu_dc_crtc *crtc, int intf)
{
	return 0;
}

int ls2k3000_dp_init(struct gsgpu_dc_crtc *crtc, int intf)
{
	return 0;
}

int ls2k3000_dp_audio_init(struct gsgpu_dc_crtc *crtc, int intf)
{
	return 0;
}

int ls2k3000_dp_noaudio_init(struct gsgpu_dc_crtc *crtc, int intf)
{
	return 0;
}

#ifndef __GSGPU_DP_H__
#define __GSGPU_DP_H__

int ls2k3000_dp_audio_init(struct gsgpu_dc_crtc *crtc, int intf);
int ls2k3000_dp_noaudio_init(struct gsgpu_dc_crtc *crtc, int intf);
int ls2k3000_dp_init(struct gsgpu_dc_crtc *crtc, int intf);
void ls2k3000_dp_suspend(struct gsgpu_dc_crtc *crtc, int intf);
int ls2k3000_dp_resume(struct gsgpu_dc_crtc *crtc, int intf);
bool ls2k3000_dp_enable(struct gsgpu_dc_crtc *crtc, int intf, bool enable);
void ls2k3000_dp_pll_set(struct gsgpu_dc_crtc *crtc, int intf, int clock);

#endif /* __GSGPU_DP_H__ */

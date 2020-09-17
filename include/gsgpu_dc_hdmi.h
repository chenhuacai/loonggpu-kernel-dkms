#ifndef __GSGPU_HDMI_H__
#define __GSGPU_HDMI_H__

int ls7a2000_hdmi_audio_init(struct gsgpu_dc_crtc *crtc, int intf);
int ls7a2000_hdmi_noaudio_init(struct gsgpu_dc_crtc *crtc, int intf);
int ls7a2000_hdmi_init(struct gsgpu_dc_crtc *crtc, int intf);
void ls7a2000_hdmi_suspend(struct gsgpu_dc_crtc *crtc, int intf);
int ls7a2000_hdmi_resume(struct gsgpu_dc_crtc *crtc, int intf);
bool ls7a2000_hdmi_enable(struct gsgpu_dc_crtc *crtc, int intf, bool enable);
void ls7a2000_hdmi_pll_set(struct gsgpu_dc_crtc *crtc, int intf, int clock);
void ls7a2000_hdmi_i2c_set(struct gsgpu_dc_crtc *crtc, int intf, bool use_gpio_i2c);

int ls2k3000_hdmi_audio_init(struct gsgpu_dc_crtc *crtc, int intf);
int ls2k3000_hdmi_noaudio_init(struct gsgpu_dc_crtc *crtc, int intf);
int ls2k3000_hdmi_init(struct gsgpu_dc_crtc *crtc, int intf);
void ls2k3000_hdmi_suspend(struct gsgpu_dc_crtc *crtc, int intf);
int ls2k3000_hdmi_resume(struct gsgpu_dc_crtc *crtc, int intf);
bool ls2k3000_hdmi_enable(struct gsgpu_dc_crtc *crtc, int intf, bool enable);
void ls2k3000_hdmi_pll_set(struct gsgpu_dc_crtc *crtc, int intf, int clock);
void ls2k3000_hdmi_i2c_set(struct gsgpu_dc_crtc *crtc, int intf, bool use_gpio_i2c);

#endif /* __GSGPU_HDMI_H__ */

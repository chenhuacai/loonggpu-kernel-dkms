#include <linux/delay.h>
#include "gsgpu.h"
#include "gsgpu_dc.h"
#include "gsgpu_dc_interface.h"
#include "gsgpu_dc_crtc.h"
#include "gsgpu_dc_reg.h"
#include "gsgpu_helper.h"

int dc_interface_noaudio_init(struct gsgpu_dc_crtc *crtc)
{
	struct gsgpu_dc *dc = crtc->dc;
	int i;

	for (i = 0; i < crtc->interfaces; i++) {
		if (crtc->intf[i].connected) {
			switch (crtc->intf[i].type) {
			case INTERFACE_HDMI:
				return dc->hw_ops->hdmi_noaudio_init(crtc, crtc->intf[i].index);
			case INTERFACE_EDP:
				return dc->hw_ops->dp_noaudio_init(crtc, crtc->intf[i].index);
			}
		}
	}
	return 0;
}

int dc_interface_audio_init(struct gsgpu_dc_crtc *crtc)
{
	struct gsgpu_dc *dc = crtc->dc;
	int i;

	for (i = 0; i < crtc->interfaces; i++) {
		if (crtc->intf[i].connected) {
			switch (crtc->intf[i].type) {
			case INTERFACE_HDMI:
				return dc->hw_ops->hdmi_audio_init(crtc, crtc->intf[i].index);
			case INTERFACE_EDP:
				return dc->hw_ops->dp_audio_init(crtc, crtc->intf[i].index);
			}
		}
	}
	return 0;
}

int dc_interface_init(struct gsgpu_dc_crtc *crtc)
{
	struct gsgpu_dc *dc = crtc->dc;
	int i;

	for (i = 0; i < crtc->interfaces; i++) {
		if (crtc->intf[i].connected) {
			switch (crtc->intf[i].type) {
			case INTERFACE_HDMI:
				return dc->hw_ops->hdmi_init(crtc, crtc->intf[i].index);
			case INTERFACE_DP:
			case INTERFACE_EDP:
				return dc->hw_ops->dp_init(crtc, crtc->intf[i].index);
			}
		}
	}
	return 0;
}

void dc_interface_suspend(struct gsgpu_dc_crtc *crtc)
{
	struct gsgpu_dc *dc = crtc->dc;
	int i;

	for (i = 0; i < crtc->interfaces; i++) {
		if (crtc->intf[i].connected) {
			switch (crtc->intf[i].type) {
			case INTERFACE_HDMI:
				dc->hw_ops->hdmi_suspend(crtc, crtc->intf[i].index);
				break;
			case INTERFACE_DP:
			case INTERFACE_EDP:
				dc->hw_ops->dp_suspend(crtc, crtc->intf[i].index);
				break;
			}
		}
	}
}

int dc_interface_resume(struct gsgpu_dc_crtc *crtc)
{
	struct gsgpu_dc *dc = crtc->dc;
	int i;

	for (i = 0; i < crtc->interfaces; i++) {
		if (crtc->intf[i].connected) {
			switch (crtc->intf[i].type) {
			case INTERFACE_HDMI:
				return dc->hw_ops->hdmi_resume(crtc, crtc->intf[i].index);
			case INTERFACE_DP:
			case INTERFACE_EDP:
				return dc->hw_ops->dp_resume(crtc, crtc->intf[i].index);
			}
		}
	}
	return 0;
}

bool dc_interface_enable(struct gsgpu_dc_crtc *crtc, bool enable)
{
	struct gsgpu_dc *dc = crtc->dc;
	int i;

	for (i = 0; i < crtc->interfaces; i++) {
		if (crtc->intf[i].connected) {
			switch (crtc->intf[i].type) {
			case INTERFACE_HDMI:
				return dc->hw_ops->hdmi_enable(crtc, crtc->intf[i].index, enable);
			case INTERFACE_DP:
			case INTERFACE_EDP:
				return dc->hw_ops->dp_enable(crtc, crtc->intf[i].index, enable);
			}
		}
	}
	return 0;
}

void dc_interface_pll_set(struct gsgpu_dc_crtc *crtc, int clock)
{
	struct gsgpu_dc *dc = crtc->dc;
	int i;

	for (i = 0; i < crtc->interfaces; i++) {
		if (crtc->intf[i].connected) {
			switch (crtc->intf[i].type) {
			case INTERFACE_HDMI:
				dc->hw_ops->hdmi_pll_set(crtc, crtc->intf[i].index, clock);
				break;
			case INTERFACE_DP:
			case INTERFACE_EDP:
				dc->hw_ops->dp_pll_set(crtc, crtc->intf[i].index, clock);
				break;
			}
		}
	}
}

void dc_interface_i2c_set(struct gsgpu_dc_crtc *crtc, bool use_gpio_i2c)
{
	struct gsgpu_dc *dc = crtc->dc;
	int i;

	for (i = 0; i < crtc->interfaces; i++) {
		switch (crtc->intf[i].type) {
		case INTERFACE_HDMI:
		case INTERFACE_DVO:
			dc->hw_ops->hdmi_i2c_set(crtc, crtc->intf[i].index, use_gpio_i2c);
			break;
		}
	}
}

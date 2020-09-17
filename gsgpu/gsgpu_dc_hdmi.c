#include <linux/delay.h>
#include "gsgpu.h"
#include "gsgpu_dc.h"
#include "gsgpu_dc_hdmi.h"
#include "gsgpu_dc_crtc.h"
#include "gsgpu_dc_reg.h"
#include "gsgpu_helper.h"

void ls7a2000_hdmi_i2c_set(struct gsgpu_dc_crtc *crtc, int intf, bool use_gpio_i2c)
{
	u32 value;
	struct gsgpu_device *adev = crtc->dc->adev;

	value = dc_readl(adev, gdc_reg->hdmi_reg_v1[intf].ctrl);
	if (use_gpio_i2c)
		value &= ~(1 << 8);
	else
		value |= (1 << 8);
	dc_writel(adev, gdc_reg->hdmi_reg_v1[intf].ctrl, value);
}

void ls7a2000_hdmi_pll_set(struct gsgpu_dc_crtc *crtc, int intf, int clock)
{
	int val;
	int count = 0;
	struct gsgpu_device *adev = crtc->dc->adev;
	dc_writel(adev, gdc_reg->hdmi_reg_v1[intf].phy_pllcfg, 0x0);

	if (clock >= 170000)
		val = (0x0 << 13) | (0x28 << 6) | (0x10 << 1) | (0 << 0);
	else if (clock >= 85000  && clock < 170000)
		val = (0x1 << 13) | (0x28 << 6) | (0x8 << 1) | (0 << 0);
	else if (clock >= 42500 && clock < 85000)
		val = (0x2 << 13) | (0x28 << 6) | (0x4 << 1) | (0 << 0);
	else if (clock >= 21250 && clock < 42500)
		val = (0x3 << 13) | (0x28 << 6) | (0x2 << 1) | (0 << 0);

	dc_writel(adev, gdc_reg->hdmi_reg_v1[intf].phy_pllcfg, val);
	mdelay(5);
	val |= (1 << 0);
	dc_writel(adev, gdc_reg->hdmi_reg_v1[intf].phy_pllcfg, val);

	/* wait pll lock */
	while (!(dc_readl(adev, gdc_reg->hdmi_reg_v1[intf].phy_pllcfg) & 0x10000)) {
		count++;
		if (count >= 1000) {
			DRM_ERROR("GSGPU HDMI PHY PLL lock failed\n");
			return;
		}
	}
}

bool ls7a2000_hdmi_enable(struct gsgpu_dc_crtc *crtc, int intf, bool enable)
{
	u32 hdmi_ctrl, hdmi_phy;
	struct gsgpu_device *adev = crtc->dc->adev;

	if (IS_ERR_OR_NULL(adev))
		return false;

	if (intf >= MAX_DC_INTERFACES)
		return false;

	hdmi_phy = 0xf02;
	hdmi_phy |= dc_readl(adev, gdc_reg->hdmi_reg_v1[intf].phy_ctrl);
	if (enable && (hdmi_phy & HDMI_PHY_CTRL_ENABLE))
		return true;

	if (!enable && (!(hdmi_phy & HDMI_PHY_CTRL_ENABLE)))
		return true;

	if (enable) {
		hdmi_phy |= HDMI_PHY_CTRL_ENABLE;
		hdmi_ctrl = dc_readl(adev, gdc_reg->hdmi_reg_v1[intf].ctrl);
		hdmi_ctrl |= HDMI_CTRL_ENABLE;
		dc_writel(adev, gdc_reg->hdmi_reg_v1[intf].ctrl, hdmi_ctrl);
	} else {
		hdmi_ctrl = dc_readl(adev, gdc_reg->hdmi_reg_v1[intf].ctrl);
		hdmi_ctrl &= ~HDMI_CTRL_ENABLE;
		dc_writel(adev, gdc_reg->hdmi_reg_v1[intf].ctrl, hdmi_ctrl);
		msleep(50);
		hdmi_phy &= ~HDMI_PHY_CTRL_ENABLE;
	}

	dc_writel(adev, gdc_reg->hdmi_reg_v1[intf].phy_ctrl, hdmi_phy);

	return true;
}

void ls7a2000_hdmi_suspend(struct gsgpu_dc_crtc *crtc, int intf)
{
	struct gsgpu_device *adev = crtc->dc->adev;

	crtc->hdmi_ctrl[intf] = dc_readl(adev, gdc_reg->hdmi_reg_v1[intf].ctrl);
}

int ls7a2000_hdmi_resume(struct gsgpu_dc_crtc *crtc, int intf)
{
	struct gsgpu_device *adev = crtc->dc->adev;

	dc_writel(adev, gdc_reg->hdmi_reg_v1[intf].ctrl, crtc->hdmi_ctrl[intf]);
	if (crtc->hdmi_ctrl[intf] & HDMI_CTRL_AUDIO_ENABLE) {
		dc_writel(adev, gdc_reg->hdmi_reg_v1[intf].zoneidle, 0x00400040);
		dc_writel(adev, gdc_reg->hdmi_reg_v1[intf].audio_ncfg, 6272);
		dc_writel(adev, gdc_reg->hdmi_reg_v1[intf].audio_ctscfg, 0x80000000);
		dc_writel(adev, gdc_reg->hdmi_reg_v1[intf].audio_infoframe, 0x15);
		dc_writel(adev, gdc_reg->hdmi_reg_v1[intf].audio_sample, 0x1);
	}

	return 0;
}

int ls7a2000_hdmi_init(struct gsgpu_dc_crtc *crtc, int intf)
{
	struct gsgpu_device *adev = crtc->dc->adev;

	dc_writel(adev, gdc_reg->hdmi_reg_v1[intf].ctrl, 0x288);
	dc_writel(adev, gdc_reg->hdmi_reg_v1[intf].phy_ctrl, 0xf02);
	dc_writel(adev, gdc_reg->hdmi_reg_v1[intf].zoneidle, 0x00400040);

	return 0;
}

int ls7a2000_hdmi_noaudio_init(struct gsgpu_dc_crtc *crtc, int intf)
{
	u32 val;
	struct gsgpu_device *adev = crtc->dc->adev;

	val = dc_readl(adev, gdc_reg->hdmi_reg_v1[intf].ctrl);
	dc_writel(adev, gdc_reg->hdmi_reg_v1[intf].ctrl, 0x288 | (val & 1));

	return 0;
}

int ls7a2000_hdmi_audio_init(struct gsgpu_dc_crtc *crtc, int intf)
{
	u32 val;
	struct gsgpu_device *adev = crtc->dc->adev;

	val = dc_readl(adev, gdc_reg->hdmi_reg_v1[intf].ctrl);
	if ((val & 0x2) && (val & 0x4))
		return 0;

	/* enable hdmi audio, but don't touch EN bit which will be
	 * update in gsgpu_hdmi_enable() */
	dc_writel(adev, gdc_reg->hdmi_reg_v1[intf].ctrl, 0x286 | (val & 0x1));

	/* Audio N 
	 * 44.1KHz * 4, dynamic update N && CTS value */
	dc_writel(adev, gdc_reg->hdmi_reg_v1[intf].audio_ncfg, 6272);

	/* Enable Send CTS */
	dc_writel(adev, gdc_reg->hdmi_reg_v1[intf].audio_ctscfg, 0x80000000);

	/* Audio AIF
	 * enable AIF,set freq,and set CC = 1, CA = 0
	 * Update AIF */
	dc_writel(adev, gdc_reg->hdmi_reg_v1[intf].audio_infoframe, 0x15);

	/* Audio Sample Packet */
	dc_writel(adev, gdc_reg->hdmi_reg_v1[intf].audio_sample, 0x1);

	return 0;
}

void ls2k3000_hdmi_i2c_set(struct gsgpu_dc_crtc *crtc, int intf, bool use_gpio_i2c)
{
	u32 value;
	struct gsgpu_device *adev = crtc->dc->adev;

	value = dc_readl(adev, gdc_reg->hdmi_reg_v2[intf].ctrl);
	if (use_gpio_i2c)
		value &= ~(1 << 8);
	else
		value |= (1 << 8);
	dc_writel(adev, gdc_reg->hdmi_reg_v2[intf].ctrl, value);
}

void ls2k3000_hdmi_pll_set(struct gsgpu_dc_crtc *crtc, int intf, int clock)
{
}

bool ls2k3000_hdmi_enable(struct gsgpu_dc_crtc *crtc, int intf, bool enable)
{
	return true;
}

void ls2k3000_hdmi_suspend(struct gsgpu_dc_crtc *crtc, int intf)
{
}

int ls2k3000_hdmi_resume(struct gsgpu_dc_crtc *crtc, int intf)
{
	return 0;
}

int ls2k3000_hdmi_init(struct gsgpu_dc_crtc *crtc, int intf)
{
	return 0;
}

int ls2k3000_hdmi_audio_init(struct gsgpu_dc_crtc *crtc, int intf)
{
	return 0;
}

int ls2k3000_hdmi_noaudio_init(struct gsgpu_dc_crtc *crtc, int intf)
{
	return 0;
}

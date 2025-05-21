#include <linux/delay.h>
#include "loonggpu.h"
#include "loonggpu_dc.h"
#include "loonggpu_dc_dp.h"
#include "loonggpu_dc_crtc.h"
#include "loonggpu_dc_reg.h"
#include "loonggpu_helper.h"

static bool dp_check_bandwidth(u32 clock, dp_feature_t *dp_param)
{
	if (clock < 540000 * 4 / 3) {
		/* 1.62G x1 */
		if (clock < 162000 * 1 / 3) {
			dp_param->dp_phy_rate = DP_PHY_1P62G;
			dp_param->dp_phy_xlane = DP_PHY_X1;
			dp_param->dp_link_rate = DP_LINK_1P62G;
			dp_param->dp_link_xlane = DP_LINK_X1;
		/* 1.62G x2 */
		} else if (clock < 162000 * 2 / 3) {
			dp_param->dp_phy_rate = DP_PHY_1P62G;
			dp_param->dp_phy_xlane = DP_PHY_X2;
			dp_param->dp_link_rate = DP_LINK_1P62G;
			dp_param->dp_link_xlane = DP_LINK_X2;
		/* 1.62G x4 */
		} else if (clock < 162000 * 4 / 3) {
			dp_param->dp_phy_rate = DP_PHY_1P62G;
			dp_param->dp_phy_xlane = DP_PHY_X4;
			dp_param->dp_link_rate = DP_LINK_1P62G;
			dp_param->dp_link_xlane = DP_LINK_X4;
		/* 2.7G x1 */
		} else if (clock< 270000 * 1 / 3) {
			dp_param->dp_phy_rate = DP_PHY_2P7G;
			dp_param->dp_phy_xlane = DP_PHY_X1;
			dp_param->dp_link_rate = DP_LINK_2P7G;
			dp_param->dp_link_xlane = DP_LINK_X1;
		/* 2.7G x2 */
		} else if (clock < 270000 * 2 / 3) {
			dp_param->dp_phy_rate = DP_PHY_2P7G;
			dp_param->dp_phy_xlane = DP_PHY_X2;
			dp_param->dp_link_rate = DP_LINK_2P7G;
			dp_param->dp_link_xlane = DP_LINK_X2;
		/* 2.7G x4 */
		} else if (clock < 270000 * 4 / 3) {
			dp_param->dp_phy_rate = DP_PHY_2P7G;
			dp_param->dp_phy_xlane = DP_PHY_X4;
			dp_param->dp_link_rate = DP_LINK_2P7G;
			dp_param->dp_link_xlane = DP_LINK_X4;
		/* 5.4G x1 */
		} else if (clock < 540000 * 1 / 3) {
			dp_param->dp_phy_rate = DP_PHY_5P4G;
			dp_param->dp_phy_xlane = DP_PHY_X1;
			dp_param->dp_link_rate = DP_LINK_5P4G;
			dp_param->dp_link_xlane = DP_LINK_X1;
		/* 5.4G x2 */
		} else if (clock < 540000 * 2 / 3) {
			dp_param->dp_phy_rate = DP_PHY_5P4G;
			dp_param->dp_phy_xlane = DP_PHY_X2;
			dp_param->dp_link_rate = DP_LINK_5P4G;
			dp_param->dp_link_xlane = DP_LINK_X2;
		/* 5.4G x4 */
		} else {
			dp_param->dp_phy_rate = DP_PHY_5P4G;
			dp_param->dp_phy_xlane = DP_PHY_X4;
			dp_param->dp_link_rate = DP_LINK_5P4G;
			dp_param->dp_link_xlane = DP_LINK_X4;
		}
		dp_param->dp_pixclk = clock;
		DRM_INFO("dp_phy_rate: %d, dp_phy_xlane: %d, dp_link_rate: %d dp_pixclk: %d\n", dp_param->dp_phy_rate,  \
							dp_param->dp_phy_xlane, dp_param->dp_link_rate, dp_param->dp_pixclk);
		return true;
	} else {
		DRM_INFO("NOTE: This pclk is not within the normal range!!\n");
		return false;
	}
}

unsigned int aux_config(struct loonggpu_device *adev, unsigned int rd_wr, aux_msg_t aux_msg, int intf)
{
	unsigned int dp_detect_flag = 0;
	unsigned int val32;
	unsigned long count;
	unsigned char i;
	u32 value;

	if (rd_wr == READ) {
		DRM_DEBUG_DRIVER("aux read addr: 0x%x\n", aux_msg.addr);
		value = dc_readl(adev, gdc_reg->dp_reg[intf].aux_channel0);
		value |= (0x1 << 1);
		dc_writel(adev, gdc_reg->dp_reg[intf].aux_channel0, value);

		value = dc_readl(adev, gdc_reg->dp_reg[intf].aux_channel0);
		value &= ~(0x1 << 3);
		dc_writel(adev, gdc_reg->dp_reg[intf].aux_channel0, value);

		dc_writel(adev, gdc_reg->dp_reg[intf].aux_channel1, aux_msg.addr & 0xfffff);
		dc_writel(adev, gdc_reg->dp_reg[intf].aux_channel2, aux_msg.size & 0xfffff);

		value = dc_readl(adev, gdc_reg->dp_reg[intf].aux_channel0);
		value |= (0x1 << 2);
		dc_writel(adev, gdc_reg->dp_reg[intf].aux_channel0, value);

		udelay(10000);

		val32 =	dc_readl(adev, gdc_reg->dp_reg[intf].aux_monitor0);
		count = 20;
		while ((val32 & 0x3) == 0) {
			val32 =	dc_readl(adev, gdc_reg->dp_reg[intf].aux_monitor0);
			if (val32 & 0x2) {
				DRM_INFO("dp transaction success!\n");
				break;
			} else if (val32 & 0x1) {
				if ((dc_readl(adev, gdc_reg->dp_reg[intf].aux_monitor7) & 0xf00) == 0) {
					DRM_INFO("dp transaction success, MON7 is 0!\n");
					break;
				} else {
					DRM_DEBUG_DRIVER("aux monitor 5 date:0x%x\n", dc_readl(adev, gdc_reg->dp_reg[intf].aux_monitor5));
					DRM_DEBUG_DRIVER("aux monitor 6 date:0x%x\n", dc_readl(adev, gdc_reg->dp_reg[intf].aux_monitor6));
					DRM_DEBUG_DRIVER("aux monitor 7 date:0x%x\n", dc_readl(adev, gdc_reg->dp_reg[intf].aux_monitor7));
					DRM_INFO("dp transaction fail!\n");
					return -1;
				}
			}
			count--;
			udelay(10000);

			/* todo can't run here. */
			if (!count) {
				DRM_DEBUG_DRIVER("NOTE: aux read nothing, because monitor 0 val is 0\n");
				DRM_DEBUG_DRIVER("aux monitor 5 date:0x%x\n", dc_readl(adev, gdc_reg->dp_reg[intf].aux_monitor5));
				DRM_DEBUG_DRIVER("aux monitor 6 date:0x%x\n", dc_readl(adev, gdc_reg->dp_reg[intf].aux_monitor6));
				DRM_DEBUG_DRIVER("aux monitor 7 date:0x%x\n", dc_readl(adev, gdc_reg->dp_reg[intf].aux_monitor7));
				dp_detect_flag = 1;
				return dp_detect_flag;
			}
		}

		for (i = 0; i <= aux_msg.size; i++) {
			DRM_DEBUG_DRIVER("aux data read: [aux base: 0x%x]: 0x%x\n", gdc_reg->dp_reg[intf].aux_monitor1 + i, \
						readb(adev->loongson_dc_rmmio + gdc_reg->dp_reg[intf].aux_monitor1 + i));
		}

	} else if (rd_wr == WRITE) {
		DRM_INFO("aux write addr: 0x%x\n", aux_msg.addr);
		value = dc_readl(adev, gdc_reg->dp_reg[intf].aux_channel0);
		value |= (0x1 << 1);
		dc_writel(adev, gdc_reg->dp_reg[intf].aux_channel0, value);

		value = dc_readl(adev, gdc_reg->dp_reg[intf].aux_channel0);
		value |= (0x1 << 3);
		dc_writel(adev, gdc_reg->dp_reg[intf].aux_channel0, value);

		dc_writel(adev, gdc_reg->dp_reg[intf].aux_channel1, aux_msg.addr & 0xfffff);
		dc_writel(adev, gdc_reg->dp_reg[intf].aux_channel2, aux_msg.size & 0xfffff);

		for (i = 0; i <= aux_msg.size; i++) {
			if (i < 8) {
				writeb((((aux_msg.data_low) >> (8*i)) & 0xff), adev->loongson_dc_rmmio + gdc_reg->dp_reg[intf].aux_channel3 + i);
				DRM_INFO("aux data write: [aux base: 0x%x]: 0x%x\n", gdc_reg->dp_reg[intf].aux_channel3 + i,  \
								readb(adev->loongson_dc_rmmio + gdc_reg->dp_reg[intf].aux_channel3 + i));
			} else
				writeb(((aux_msg.data_high >> (8 * (i - 8))) & 0xff), adev->loongson_dc_rmmio + gdc_reg->dp_reg[intf].aux_channel3 + i);
		}

		value = dc_readl(adev, gdc_reg->dp_reg[intf].aux_channel0);
		value |= (0x1 << 2);
		dc_writel(adev, gdc_reg->dp_reg[intf].aux_channel0, value);

		udelay(10000);

		val32 = dc_readl(adev, gdc_reg->dp_reg[intf].aux_monitor0);
		count = 20;
		while ((val32 & 0x3) == 0) {
			val32 = dc_readl(adev, gdc_reg->dp_reg[intf].aux_monitor0);
			if (val32 & 0x2) {
				DRM_INFO("dp transaction success!\n");
				break;
			} else if (val32 & 0x1) {
				if ((dc_readl(adev, gdc_reg->dp_reg[intf].aux_monitor7) & 0xf00) == 0) {
					DRM_INFO("dp transaction success, MON7 is 0!\n");
					break;
				} else {
					DRM_INFO("aux monitor 5 date:0x%x\n", dc_readl(adev, gdc_reg->dp_reg[intf].aux_monitor5));
					DRM_INFO("aux monitor 6 date:0x%x\n", dc_readl(adev, gdc_reg->dp_reg[intf].aux_monitor6));
					DRM_INFO("aux monitor 7 date:0x%x\n", dc_readl(adev, gdc_reg->dp_reg[intf].aux_monitor7));
					DRM_INFO("dp transaction fail!\n");
					return -1;
				}
			}
			count--;
			udelay(1000);

			/* todo can't run here. */
			if (!count) {
				DRM_INFO("NOTE: aux read nothing, because monitor 0 val is 0\n");
				DRM_INFO("aux monitor 5 date:0x%x\n", dc_readl(adev, gdc_reg->dp_reg[intf].aux_monitor5));
				DRM_INFO("aux monitor 6 date:0x%x\n", dc_readl(adev, gdc_reg->dp_reg[intf].aux_monitor6));
				DRM_INFO("aux monitor 7 date:0x%x\n", dc_readl(adev, gdc_reg->dp_reg[intf].aux_monitor7));
				dp_detect_flag = 1;
				return dp_detect_flag;
			}
		}
	}

	return 0;
}

static void dp_phy_init(struct loonggpu_device *adev, dp_feature_t dp_param, int intf)
{
	uint64_t CLK_HS;
	uint64_t pixelclk_div_N;
	uint64_t pixelclk_div_F;
	uint32_t ln0_vswing, ln0_preemp;
	uint32_t ln1_vswing, ln1_preemp;
	uint32_t ln2_vswing, ln2_preemp;
	uint32_t ln3_vswing, ln3_preemp;
	u32 value;

	/* enable phy vswing */
	value = dc_readl(adev, gdc_reg->dp_reg[intf].phy_cfg0 + 0x2c);
	value |= (0xf << 6);
	dc_writel(adev, gdc_reg->dp_reg[intf].phy_cfg0 + 0x2c, value);

	/* set phy rate & lane */
	value = dc_readl(adev, gdc_reg->dp_reg[intf].phy_cfg0);
	value &= ~(0x7 << 0x8);
	dc_writel(adev, gdc_reg->dp_reg[intf].phy_cfg0, value);

	value = dc_readl(adev, gdc_reg->dp_reg[intf].phy_cfg0);
	value |= dp_param.dp_phy_rate << 0x8;
	dc_writel(adev, gdc_reg->dp_reg[intf].phy_cfg0, value);

	value = dc_readl(adev, gdc_reg->dp_reg[intf].phy_cfg0);
	value &= ~(0x3 << 0x1);
	dc_writel(adev, gdc_reg->dp_reg[intf].phy_cfg0, value);

	value = dc_readl(adev, gdc_reg->dp_reg[intf].phy_cfg0);
	value |= dp_param.dp_phy_xlane << 0x1;
	dc_writel(adev, gdc_reg->dp_reg[intf].phy_cfg0, value);

	ln0_vswing = 0;
	ln1_vswing = 0;
	ln2_vswing = 0;
	ln3_vswing = 0;
	value = ln0_vswing | (ln1_vswing << 3) | (ln2_vswing << 6) | (ln3_vswing << 9);
	dc_writel(adev, gdc_reg->dp_reg[intf].phy_cfg7, value);
	udelay(1000000);

	// set pre-emphasis
	ln0_preemp = 0x0;
	ln1_preemp = 0x0;
	ln2_preemp = 0x0;
	ln3_preemp = 0x0;
	value = dc_readl(adev, gdc_reg->dp_reg[intf].phy_cfg2);
	value &= 0xf;
	dc_writel(adev, gdc_reg->dp_reg[intf].phy_cfg2, value);

	value = dc_readl(adev, gdc_reg->dp_reg[intf].phy_cfg2);
	value |= (ln0_preemp << 8) | (ln1_preemp << 10) | (ln2_preemp << 12) | (ln3_preemp << 14);
	dc_writel(adev, gdc_reg->dp_reg[intf].phy_cfg2, value);
	udelay(1000000);

	/* 2k3000 default */
	CLK_HS = 2700;
	pixelclk_div_N = CLK_HS * 1000 / dp_param.dp_pixclk;
	pixelclk_div_F = CLK_HS * 1000 * 65536 / dp_param.dp_pixclk - pixelclk_div_N * 65536;

	/* DP/EDP phy reg 12 TODO*/
	value = dc_readl(adev, gdc_reg->dp_reg[intf].phy_cfg12);
	value &= ~(0xffffffff);
	dc_writel(adev, gdc_reg->dp_reg[intf].phy_cfg12, value);

	value = dc_readl(adev, gdc_reg->dp_reg[intf].phy_cfg12);
	value |= (0x1 << 31) | (pixelclk_div_F << 8) | pixelclk_div_N;
	dc_writel(adev, gdc_reg->dp_reg[intf].phy_cfg12, value);

	/* enable phy tx */
	value = dc_readl(adev, gdc_reg->dp_reg[intf].phy_cfg0);
	value &= ~0x1;
	dc_writel(adev, gdc_reg->dp_reg[intf].phy_cfg0, value);

	value = dc_readl(adev, gdc_reg->dp_reg[intf].phy_cfg0);
	value |= 0x1;
	dc_writel(adev, gdc_reg->dp_reg[intf].phy_cfg0, value);

	DRM_INFO("wait dp phy ready......\n");
	DRM_INFO("addr_dp_phy_base + 0x0 = %x \n", dc_readl(adev, gdc_reg->dp_reg[intf].phy_cfg0));
	DRM_INFO("addr_dp_phy_base + 0x4 = %x \n", dc_readl(adev, gdc_reg->dp_reg[intf].phy_cfg1));
	DRM_INFO("addr_dp_phy_base + 0x8 = %x \n", dc_readl(adev, gdc_reg->dp_reg[intf].phy_cfg2));
	DRM_INFO("addr_dp_phy_base + 0xc = %x \n", dc_readl(adev, gdc_reg->dp_reg[intf].phy_cfg3));
	DRM_INFO("addr_dp_phy_base + 0x10 = %x \n", dc_readl(adev, gdc_reg->dp_reg[intf].phy_cfg4));
	DRM_INFO("addr_dp_phy_base + 0x14 = %x \n", dc_readl(adev, gdc_reg->dp_reg[intf].phy_cfg5));
	DRM_INFO("addr_dp_phy_base + 0x18 = %x \n", dc_readl(adev, gdc_reg->dp_reg[intf].phy_cfg6));
	DRM_INFO("addr_dp_phy_base + 0x1c = %x \n", dc_readl(adev, gdc_reg->dp_reg[intf].phy_cfg7));
	DRM_INFO("addr_dp_phy_base + 0x20 = %x \n", dc_readl(adev, gdc_reg->dp_reg[intf].phy_cfg8));
	DRM_INFO("addr_dp_phy_base + 0x30 = %x \n", dc_readl(adev, gdc_reg->dp_reg[intf].phy_cfg12));
	DRM_INFO("addr_dp_phy_base + 0x80 = %x \n", dc_readl(adev, gdc_reg->dp_reg[intf].phy_monitor0));
	DRM_INFO("addr_dp_phy_base + 0x84 = %x \n", dc_readl(adev, gdc_reg->dp_reg[intf].phy_monitor1));
	DRM_INFO("addr_dp_phy_base + 0x88 = %x \n", dc_readl(adev, gdc_reg->dp_reg[intf].phy_monitor2));

	/* wait phy ready */
	while ((dc_readl(adev, gdc_reg->dp_reg[intf].phy_monitor0) & 0x3) != 0x3);

	DRM_INFO("dp phy ready......\n");
}

static void dp_link_init(struct loonggpu_device *adev, dp_feature_t dp_param, int intf, struct dc_timing_info *timing)
{
	uint32_t phy_rate;
	uint32_t phy_lane;
	uint32_t link_rate;
	uint64_t link_lane;
	uint32_t mode_bpc;
	uint32_t tu_video_size;
	uint64_t dp_link_clk;
	uint64_t tmp;
	uint64_t dp_color_ratio = 1;
	uint32_t dp_color_depth = 8;
	u32 value;

	/* color mode */
	if(dp_color_depth == 8)
		mode_bpc = 0;
	else if(dp_color_depth == 10)
		mode_bpc = 1;
	else {
		DRM_INFO("dp color depth erro! use default value\n");
		mode_bpc = 0;
	}

	/* dp MSA */
	value = dc_readl(adev,  gdc_reg->dp_reg[intf].sdp_cfg0);
	value |= (0x1 << 30);
	dc_writel(adev,  gdc_reg->dp_reg[intf].sdp_cfg0, value);

	value = ((timing->vtotal - timing->vsync_start) << 16) | (timing->htotal - timing->hsync_start);
	dc_writel(adev,  gdc_reg->dp_reg[intf].sdp_cfg62, value);

	value = (timing->vtotal << 16) | timing->htotal;
	dc_writel(adev,  gdc_reg->dp_reg[intf].sdp_cfg63, value);

	value = (timing->vdisplay << 16) | timing->hdisplay;
	dc_writel(adev,  gdc_reg->dp_reg[intf].sdp_cfg64, value);

	value = (timing->vsync_end - (timing->vsync_start << 16)) | (timing->hsync_end - timing->hsync_start);
	dc_writel(adev,  gdc_reg->dp_reg[intf].sdp_cfg65, value);

	dc_writel(adev,  gdc_reg->dp_reg[intf].sdp_cfg61, 0x1);

	value = dc_readl(adev,  gdc_reg->dp_reg[intf].link_cfg1);
	value &= ~(0xf << 16);
	dc_writel(adev,  gdc_reg->dp_reg[intf].link_cfg1, value);

	value = dc_readl(adev,  gdc_reg->dp_reg[intf].link_cfg1);
	value |= (mode_bpc << 16);
	dc_writel(adev,  gdc_reg->dp_reg[intf].link_cfg1, value);

	/* link rate & lane count */
	value = dc_readl(adev,  gdc_reg->dp_reg[intf].link_cfg1);
	value &= ~(0xff);
	dc_writel(adev,  gdc_reg->dp_reg[intf].link_cfg1, value);

	value = dc_readl(adev,  gdc_reg->dp_reg[intf].link_cfg1);
	value |= dp_param.dp_link_rate;
	dc_writel(adev,  gdc_reg->dp_reg[intf].link_cfg1, value);

	value = dc_readl(adev,  gdc_reg->dp_reg[intf].link_cfg1);
	value &= ~(0xff << 8);
	dc_writel(adev,  gdc_reg->dp_reg[intf].link_cfg1, value);

	value = dc_readl(adev,  gdc_reg->dp_reg[intf].link_cfg1);
	value |= (dp_param.dp_link_xlane << 8);
	dc_writel(adev,  gdc_reg->dp_reg[intf].link_cfg1, value);

	phy_rate = (dc_readl(adev,  gdc_reg->dp_reg[intf].phy_cfg0) >> 8) & 0x7;
	phy_lane = (dc_readl(adev,  gdc_reg->dp_reg[intf].phy_cfg0) >> 1) & 0x3;
	link_rate = (dc_readl(adev,  gdc_reg->dp_reg[intf].link_cfg1) & 0xff);
	link_lane = (dc_readl(adev,  gdc_reg->dp_reg[intf].link_cfg1) >> 8) & 0xff;

	if (!(((link_rate == DP_LINK_1P62G) && (phy_rate == DP_PHY_1P62G)) ||
	     ((link_rate == DP_LINK_2P16G) && (phy_rate == DP_PHY_2P16G)) ||
	     ((link_rate == DP_LINK_2P43G) && (phy_rate == DP_PHY_2P43G)) ||
	     ((link_rate == DP_LINK_2P7G ) && (phy_rate == DP_PHY_2P7G )) ||
	     ((link_rate == DP_LINK_3P24G) && (phy_rate == DP_PHY_3P24G)) ||
	     ((link_rate == DP_LINK_4P32G) && (phy_rate == DP_PHY_4P32G)) ||
	     ((link_rate == DP_LINK_5P4G ) && (phy_rate == DP_PHY_5P4G )))) {
		DRM_INFO("dp rate ERROR......\n");
	}

	if (!(((link_lane == DP_LINK_X1) && (phy_lane == DP_PHY_X1)) ||
	     ((link_lane == DP_LINK_X2) && (phy_lane == DP_PHY_X2)) ||
	     ((link_lane == DP_LINK_X4) && (phy_lane == DP_PHY_X4)))) {
		DRM_INFO("dp lane ERROR......\n");
	}

	if (link_rate == DP_LINK_1P62G) {
		dp_link_clk = 162;
	} else if (link_rate == DP_LINK_2P16G) {
	         dp_link_clk = 216;
	} else if (link_rate == DP_LINK_2P43G) {
	         dp_link_clk = 243;
	} else if (link_rate == DP_LINK_2P7G) {
	         dp_link_clk = 270;
	} else if (link_rate == DP_LINK_3P24G) {
	         dp_link_clk = 324;
	} else if (link_rate == DP_LINK_4P32G) {
	         dp_link_clk = 432;
	} else if (link_rate == DP_LINK_5P4G) {
	         dp_link_clk = 540;
	} else {
	         DRM_INFO("dp link rate ERROR......\n");
	}

	/* set tu size */
	tmp  = ((dp_param.dp_pixclk * 3 * dp_color_ratio * 64) / (dp_link_clk * link_lane)) / 1000;
	tu_video_size = (unsigned int)(tmp & 0xffffffff) + 1;

	DRM_INFO("==========================================================\n");
	DRM_INFO("pixclk: 0x%x\n", dp_param.dp_pixclk);
	DRM_INFO("dp_color_ratio: 0x%llx\n", dp_color_ratio);
	DRM_INFO("dp_link_clk: 0x%llx\n", dp_link_clk);
	DRM_INFO("link_lane: 0x%llx\n", link_lane);

	DRM_INFO("tmp: 0x%llx\n", tmp);
	DRM_INFO("tu_video_size: 0x%x\n", tu_video_size);
	DRM_INFO("==========================================================\n");


	value = dc_readl(adev,  gdc_reg->dp_reg[intf].link_cfg4);
	value &= ~(0xff);
	dc_writel(adev,  gdc_reg->dp_reg[intf].link_cfg4, value);

	value = dc_readl(adev,  gdc_reg->dp_reg[intf].link_cfg4);
	value |= tu_video_size;
	dc_writel(adev,  gdc_reg->dp_reg[intf].link_cfg4, value);
}

static void dp_soft_training(struct loonggpu_device *adev, dp_feature_t dp_param, int intf)
{
	unsigned int ln0_vswing, ln0_vswing_max;
	unsigned int ln0_preemp, ln0_preemp_max;
	unsigned int ln1_vswing, ln1_vswing_max;
	unsigned int ln1_preemp, ln1_preemp_max;
	unsigned int ln2_vswing, ln2_vswing_max;
	unsigned int ln2_preemp, ln2_preemp_max;
	unsigned int ln3_vswing, ln3_vswing_max;
	unsigned int ln3_preemp, ln3_preemp_max;
	unsigned int ln0_set;
	unsigned int ln1_set;
	unsigned int ln2_set;
	unsigned int ln3_set;
	unsigned int phy_ln0_vswing;
	unsigned int phy_ln1_vswing;
	unsigned int phy_ln2_vswing;
	unsigned int phy_ln3_vswing;
	unsigned int dp_detect_flag = 0;
	unsigned int val;
	unsigned int tps3_flag = 0;
	aux_msg_t aux_data;
	u32 value = 0;

	uint32_t ln0_cr_done, ln1_cr_done, ln2_cr_done, ln3_cr_done, cr_done; // CR DONE
	uint32_t ln0_eq_done, ln1_eq_done, ln2_eq_done, ln3_eq_done, eq_done; // CHANNEL EQ DONE
	uint32_t ln0_sl_done, ln1_sl_done, ln2_sl_done, ln3_sl_done, sl_done; // SYMBOL LOCKED
	uint32_t interlane_align_done, lt_done;
	uint32_t lt_cnt = 0;

	cr_done = 0; // CR DONE
	eq_done = 0; // CHANNEL EQ DONE
	sl_done = 0; // SYMBOL LOCKED

	/* dp soft reset */
	value = dc_readl(adev, gdc_reg->dp_reg[intf].link_cfg0);
	value |= (1 << 31);
	dc_writel(adev, gdc_reg->dp_reg[intf].link_cfg0, value);

	/* TPS1*/
	/* enable dp TPS1 */
	dc_writel(adev, gdc_reg->dp_reg[intf].link_cfg0, 0x3850038b);

	aux_data.addr      = 0x0;
	aux_data.size      = 5;
	aux_data.data_low  = 0;
	dp_detect_flag = aux_config(adev, READ, aux_data, intf);

	if (dp_detect_flag == 1)
		goto end;

	aux_data.addr      = 0x2;
	aux_data.size      = 0;
	aux_data.data_low  = 0;
	aux_config(adev, READ, aux_data, intf);

	tps3_flag = (dc_readl(adev,  gdc_reg->dp_reg[intf].aux_monitor1) >> 6) & 0x1;
	if(tps3_flag == 1)
		DRM_INFO("TPS3 supported...\n");

	aux_data.addr      = 0x600;
	aux_data.size      = 0;
	aux_data.data_low  = 0x2; // power down
	aux_config(adev, WRITE, aux_data, intf);
	udelay(10000);

	aux_data.addr      = 0x600;
	aux_data.size      = 0;
	aux_data.data_low  = 0x1; // power up
	aux_config(adev, WRITE, aux_data, intf);
	udelay(10000);

	aux_data.addr      = 0x600;
	aux_data.size      = 0;
	aux_data.data_low  = 0x1; // power up twice
	aux_config(adev, WRITE, aux_data, intf);
	udelay(10000);

	aux_data.addr      = 0x100;
	aux_data.size      = 0;
	aux_data.data_low  = dp_param.dp_link_rate;
	aux_config(adev, WRITE, aux_data, intf);

	aux_data.addr      = 0x101;
	aux_data.size      = 0;
	aux_data.data_low  = 0;
	aux_config(adev, READ, aux_data, intf);

	aux_data.addr      = 0x101;
	aux_data.size      = 0;
	aux_data.data_low  = 0xa0 | dp_param.dp_link_xlane; // link lane NUM
	aux_config(adev, WRITE, aux_data, intf);

	aux_data.addr      = 0x111; // MSTM_CTRL
	aux_data.size      = 0;
	aux_data.data_low  = 0;
	aux_config(adev, WRITE, aux_data, intf);

	aux_data.addr      = 0x107;
	aux_data.size      = 0;
	aux_data.data_low  = 0x10;
	aux_config(adev, WRITE, aux_data, intf);

	aux_data.addr      = 0x101;
	aux_data.size      = 0;
	aux_data.data_low  = 0xa0 | dp_param.dp_link_xlane; // link lane NUM
	aux_config(adev, WRITE, aux_data, intf);

	aux_data.addr      = 0x102;
	aux_data.size      = 0;
	aux_data.data_low  = 0x21; // set TPS1, set Vswing & preemphasis = level0
	aux_config(adev, WRITE, aux_data, intf);


	DRM_INFO("wait for CR_DONE!\n");
	udelay(10000);

CR_LOOP:
	/* training lane req from sink */
	aux_data.addr      = 0x206;
	aux_data.size      = 1;
	aux_config(adev, READ, aux_data, intf);

	ln0_vswing = (dc_readl(adev, gdc_reg->dp_reg[intf].aux_monitor1) >> 0) & 0x3;
	ln0_preemp = (dc_readl(adev, gdc_reg->dp_reg[intf].aux_monitor1) >> 2) & 0x3;

	ln1_vswing = (dc_readl(adev, gdc_reg->dp_reg[intf].aux_monitor1) >> 4) & 0x3;
	ln1_preemp = (dc_readl(adev, gdc_reg->dp_reg[intf].aux_monitor1) >> 6) & 0x3;

	ln2_vswing = (dc_readl(adev, gdc_reg->dp_reg[intf].aux_monitor1) >> 8) & 0x3;
	ln2_preemp = (dc_readl(adev, gdc_reg->dp_reg[intf].aux_monitor1) >> 10) & 0x3;

	ln3_vswing = (dc_readl(adev, gdc_reg->dp_reg[intf].aux_monitor1) >> 12) & 0x3;
	ln3_preemp = (dc_readl(adev, gdc_reg->dp_reg[intf].aux_monitor1) >> 14) & 0x3;

	phy_ln0_vswing = 4 - lt_cnt;
	phy_ln1_vswing = 4 - lt_cnt;
	phy_ln2_vswing = 4 - lt_cnt;
	phy_ln3_vswing = 4 - lt_cnt;

	ln0_vswing = lt_cnt;
	ln1_vswing = lt_cnt;
	ln2_vswing = lt_cnt;
	ln3_vswing = lt_cnt;

	/* vswing */
	ln0_vswing_max = (ln0_vswing == 0x3) ? 1 : 0;
	ln1_vswing_max = (ln1_vswing == 0x3) ? 1 : 0;
	ln2_vswing_max = (ln2_vswing == 0x3) ? 1 : 0;
	ln3_vswing_max = (ln3_vswing == 0x3) ? 1 : 0;
	ln0_preemp_max = (ln0_preemp == 0x3) ? 1 : 0;
	ln1_preemp_max = (ln1_preemp == 0x3) ? 1 : 0;
	ln2_preemp_max = (ln2_preemp == 0x3) ? 1 : 0;
	ln3_preemp_max = (ln3_preemp == 0x3) ? 1 : 0;

	/* training lane set */
	ln0_set = ln0_vswing | (ln0_vswing_max << 2) | (ln0_preemp << 3) | (ln0_preemp_max << 5);
	ln1_set = ln1_vswing | (ln1_vswing_max << 2) | (ln1_preemp << 3) | (ln1_preemp_max << 5);
	ln2_set = ln2_vswing | (ln2_vswing_max << 2) | (ln2_preemp << 3) | (ln2_preemp_max << 5);
	ln3_set = ln3_vswing | (ln3_vswing_max << 2) | (ln3_preemp << 3) | (ln3_preemp_max << 5);


	aux_data.addr      = 0x103;
	aux_data.size      = 0;
	aux_data.data_low  = 0;
	aux_data.data_low  = ln0_set;
	aux_data.data_high = 0;
	aux_config(adev, WRITE, aux_data, intf);

	aux_data.addr      = 0x104;
	aux_data.size      = 0;
	aux_data.data_low  = 0;
	aux_data.data_low  = ln1_set;
	aux_data.data_high = 0;
	aux_config(adev, WRITE, aux_data, intf);

	aux_data.addr      = 0x105;
	aux_data.size      = 0;
	aux_data.data_low  = 0;
	aux_data.data_low  = ln2_set;
	aux_data.data_high = 0;
	aux_config(adev, WRITE, aux_data, intf);

	aux_data.addr      = 0x106;
	aux_data.size      = 0;
	aux_data.data_low  = 0;
	aux_data.data_low  = ln3_set;
	aux_data.data_high = 0;
	aux_config(adev, WRITE, aux_data, intf);

	udelay(10000);

	aux_data.addr      = 0x202;
	aux_data.size      = 5;
	aux_config(adev, READ, aux_data, intf);

	ln0_cr_done = (dc_readl(adev, gdc_reg->dp_reg[intf].aux_monitor1) >> 0x0) & 0x1;
	ln1_cr_done = (dc_readl(adev, gdc_reg->dp_reg[intf].aux_monitor1) >> 0x4) & 0x1;
	ln2_cr_done = (dc_readl(adev, gdc_reg->dp_reg[intf].aux_monitor1) >> 0x8) & 0x1;
	ln3_cr_done = (dc_readl(adev, gdc_reg->dp_reg[intf].aux_monitor1) >> 0xc) & 0x1;

	ln0_eq_done = (dc_readl(adev, gdc_reg->dp_reg[intf].aux_monitor1) >> 0x1) & 0x1;
	ln1_eq_done = (dc_readl(adev, gdc_reg->dp_reg[intf].aux_monitor1) >> 0x5) & 0x1;
	ln2_eq_done = (dc_readl(adev, gdc_reg->dp_reg[intf].aux_monitor1) >> 0x9) & 0x1;
	ln3_eq_done = (dc_readl(adev, gdc_reg->dp_reg[intf].aux_monitor1) >> 0xd) & 0x1;

	ln0_sl_done = (dc_readl(adev, gdc_reg->dp_reg[intf].aux_monitor1) >> 0x2) & 0x1;
	ln1_sl_done = (dc_readl(adev, gdc_reg->dp_reg[intf].aux_monitor1) >> 0x6) & 0x1;
	ln2_sl_done = (dc_readl(adev, gdc_reg->dp_reg[intf].aux_monitor1) >> 0xa) & 0x1;
	ln3_sl_done = (dc_readl(adev, gdc_reg->dp_reg[intf].aux_monitor1) >> 0xe) & 0x1;


	if (dp_param.dp_link_xlane == 4)
		cr_done = ln0_cr_done & ln1_cr_done & ln2_cr_done & ln3_cr_done;
	else if (dp_param.dp_link_xlane == 2)
		cr_done = ln0_cr_done & ln1_cr_done;
	else if (dp_param.dp_link_xlane == 1)
		cr_done = ln0_cr_done;

	lt_cnt++;

	if (!cr_done) {
		if (lt_cnt == 4) { // max lt count
			goto TPS_SEL;
		} else {
			goto CR_LOOP;
		}
	}

TPS_SEL:
	if (tps3_flag == 1)
		goto TPS3;
	else
		goto TPS2;

TPS2:
	lt_cnt = 0;
	DRM_INFO("set TPS2...\n");
	aux_data.addr      = 0x102;
	aux_data.size      = 0;
	aux_data.data_low  = 0x22; // set TPS2 for sink
	aux_config(adev, WRITE, aux_data, intf);

	dc_writel(adev, gdc_reg->dp_reg[intf].link_cfg0, 0x3810038b | (0x2 << 22)); // enable TPS2
	goto EQ_SEQUENCE;

TPS3:
	lt_cnt = 0;
	DRM_INFO("set TPS3...\n");
	aux_data.addr      = 0x102;
	aux_data.size      = 0;
	aux_data.data_low  = 0x23; // set TPS3 for sink
	aux_config(adev, WRITE, aux_data, intf);

	dc_writel(adev, gdc_reg->dp_reg[intf].link_cfg0, 0x3810038b | (0x4 << 22)); // enable TPS3
	goto EQ_SEQUENCE;

EQ_SEQUENCE:


	DRM_INFO("wait a second!\n");
	udelay(40000);

	/* training lane req from sink */
	aux_data.addr      = 0x206;
	aux_data.size      = 1;
	aux_config(adev, READ, aux_data, intf);

	ln0_vswing = (dc_readl(adev, gdc_reg->dp_reg[intf].aux_monitor1) >> 0) & 0x3;
	ln0_preemp = (dc_readl(adev, gdc_reg->dp_reg[intf].aux_monitor1) >> 2) & 0x3;
	ln1_vswing = (dc_readl(adev, gdc_reg->dp_reg[intf].aux_monitor1) >> 4) & 0x3;
	ln1_preemp = (dc_readl(adev, gdc_reg->dp_reg[intf].aux_monitor1) >> 6) & 0x3;
	ln2_vswing = (dc_readl(adev, gdc_reg->dp_reg[intf].aux_monitor1) >> 8) & 0x3;
	ln2_preemp = (dc_readl(adev, gdc_reg->dp_reg[intf].aux_monitor1) >> 10) & 0x3;
	ln3_vswing = (dc_readl(adev, gdc_reg->dp_reg[intf].aux_monitor1) >> 12) & 0x3;
	ln3_preemp = (dc_readl(adev, gdc_reg->dp_reg[intf].aux_monitor1) >> 14) & 0x3;

	/* 0 or 1, 1; 2, 3/4; 3, 1/2; others, 1/4 */
	phy_ln0_vswing = 4 - ln0_vswing;
	phy_ln1_vswing = 4 - ln1_vswing;
	phy_ln2_vswing = 4 - ln2_vswing;
	phy_ln3_vswing = 4 - ln3_vswing;

	ln0_vswing_max = (ln0_vswing == 0x3) ? 1 : 0;
	ln1_vswing_max = (ln1_vswing == 0x3) ? 1 : 0;
	ln2_vswing_max = (ln2_vswing == 0x3) ? 1 : 0;
	ln3_vswing_max = (ln3_vswing == 0x3) ? 1 : 0;
	ln0_preemp_max = (ln0_preemp == 0x3) ? 1 : 0;
	ln1_preemp_max = (ln1_preemp == 0x3) ? 1 : 0;
	ln2_preemp_max = (ln2_preemp == 0x3) ? 1 : 0;
	ln3_preemp_max = (ln3_preemp == 0x3) ? 1 : 0;

	/* training lane set */
	ln0_set = ln0_vswing | (ln0_vswing_max << 2) | (ln0_preemp << 3) | (ln0_preemp_max << 5);
	ln1_set = ln1_vswing | (ln1_vswing_max << 2) | (ln1_preemp << 3) | (ln1_preemp_max << 5);
	ln2_set = ln2_vswing | (ln2_vswing_max << 2) | (ln2_preemp << 3) | (ln2_preemp_max << 5);
	ln3_set = ln3_vswing | (ln3_vswing_max << 2) | (ln3_preemp << 3) | (ln3_preemp_max << 5);
	DRM_INFO("ln0_set = %x, ln1_set = %x, ln2_set = %x, ln3_set = %x\n", ln0_set, ln1_set, ln2_set, ln3_set);


	aux_data.addr      = 0x103;
	aux_data.size      = 0;
	aux_data.data_low  = 0;
	aux_data.data_low  = ln0_set;
	aux_data.data_high = 0;
	aux_config(adev, WRITE, aux_data, intf);

	aux_data.addr      = 0x104;
	aux_data.size      = 0;
	aux_data.data_low  = 0;
	aux_data.data_low  = ln1_set;
	aux_data.data_high = 0;
	aux_config(adev, WRITE, aux_data, intf);

	aux_data.addr      = 0x105;
	aux_data.size      = 0;
	aux_data.data_low  = 0;
	aux_data.data_low  = ln2_set;
	aux_data.data_high = 0;
	aux_config(adev, WRITE, aux_data, intf);

	aux_data.addr      = 0x106;
	aux_data.size      = 0;
	aux_data.data_low  = 0;
	aux_data.data_low  = ln3_set;
	aux_data.data_high = 0;
	aux_config(adev, WRITE, aux_data, intf);

	DRM_INFO("wait a second!\n");
	udelay(40000);

	aux_data.addr      = 0x202;
	aux_data.size      = 5;
	val = aux_config(adev, READ, aux_data, intf);

	ln0_cr_done = (dc_readl(adev, gdc_reg->dp_reg[intf].aux_monitor1) >> 0x0) & 0x1;
	ln1_cr_done = (dc_readl(adev, gdc_reg->dp_reg[intf].aux_monitor1) >> 0x4) & 0x1;
	ln2_cr_done = (dc_readl(adev, gdc_reg->dp_reg[intf].aux_monitor1) >> 0x8) & 0x1;
	ln3_cr_done = (dc_readl(adev, gdc_reg->dp_reg[intf].aux_monitor1) >> 0xc) & 0x1;

	ln0_eq_done = (dc_readl(adev, gdc_reg->dp_reg[intf].aux_monitor1) >> 0x1) & 0x1;
	ln1_eq_done = (dc_readl(adev, gdc_reg->dp_reg[intf].aux_monitor1) >> 0x5) & 0x1;
	ln2_eq_done = (dc_readl(adev, gdc_reg->dp_reg[intf].aux_monitor1) >> 0x9) & 0x1;
	ln3_eq_done = (dc_readl(adev, gdc_reg->dp_reg[intf].aux_monitor1) >> 0xd) & 0x1;

	ln0_sl_done = (dc_readl(adev, gdc_reg->dp_reg[intf].aux_monitor1) >> 0x2) & 0x1;
	ln1_sl_done = (dc_readl(adev, gdc_reg->dp_reg[intf].aux_monitor1) >> 0x6) & 0x1;
	ln2_sl_done = (dc_readl(adev, gdc_reg->dp_reg[intf].aux_monitor1) >> 0xa) & 0x1;
	ln3_sl_done = (dc_readl(adev, gdc_reg->dp_reg[intf].aux_monitor1) >> 0xe) & 0x1;

	interlane_align_done = (dc_readl(adev, gdc_reg->dp_reg[intf].aux_monitor1) >> 16) & 0x1;

	if (dp_param.dp_link_xlane == 4)
		lt_done = ln0_cr_done & ln1_cr_done & ln2_cr_done & ln3_cr_done
		        & ln0_eq_done & ln1_eq_done & ln2_eq_done & ln3_eq_done
		        & ln0_sl_done & ln1_sl_done & ln2_sl_done & ln3_sl_done
                        & interlane_align_done;
	else if (dp_param.dp_link_xlane == 2)
		lt_done = ln0_cr_done & ln1_cr_done
		        & ln0_eq_done & ln1_eq_done
		        & ln0_sl_done & ln1_sl_done
                        & interlane_align_done;
	else if (dp_param.dp_link_xlane == 1)
		lt_done = ln0_cr_done
		        & ln0_eq_done
		        & ln0_sl_done
                        & interlane_align_done;

	DRM_INFO("lt_done = 0x%x\n", lt_done);

	if (lt_done == 1){
		goto EQ_END;
	} else {
		DRM_INFO("ln0_cr_done = 0x%x\n, ln1_cr_done = 0x%x\n, ln2_cr_done = 0x%x\n, ln3_cr_done = 0x%x!\n",  \
									ln0_cr_done, ln1_cr_done, ln2_cr_done, ln3_cr_done);
		DRM_INFO("ln0_eq_done = 0x%x\n, ln1_eq_done = 0x%x\n, ln2_eq_done = 0x%x\n, ln3_eq_done = 0x%x!\n",  \
										ln0_eq_done, ln1_eq_done, ln2_eq_done, ln3_eq_done);
		DRM_INFO("ln0_sl_done = 0x%x\n, ln1_sl_done = 0x%x\n, ln2_sl_done = 0x%x\n, ln3_sl_done = 0x%x!\n", \
									ln0_sl_done, ln1_sl_done, ln2_sl_done, ln3_sl_done);
		DRM_INFO("interlane_align_done = 0x%x\n", interlane_align_done);
	}

	lt_cnt++;
	if (lt_cnt < 4) {
		DRM_INFO("lt_cnt = %x\n", lt_cnt);
		goto EQ_SEQUENCE;
	}

EQ_END:
	aux_data.addr      = 0x102;
	aux_data.size      = 0;
	aux_data.data_low  = 0x0;
	aux_config(adev, WRITE, aux_data, intf);
	udelay(10000);

end:
	dc_writel(adev, gdc_reg->dp_reg[intf].link_cfg0, 0x3830038b);
	value = dc_readl(adev, gdc_reg->dp_reg[intf].link_cfg0);
	value |= (0x3 << 20);
	dc_writel(adev, gdc_reg->dp_reg[intf].link_cfg0, value);

	return;
}

static int dp_aux_init(struct loonggpu_device *adev, int intf)
{
	u32 value;

	value = dc_readl(adev, gdc_reg->dp_reg[intf].aux_channel0);
	value |= (0x1 << 1);
	dc_writel(adev, gdc_reg->dp_reg[intf].aux_channel0, value);

	dc_writel(adev, gdc_reg->dp_reg[intf].aux_channel8, 0x1a0ffff8);

	value = dc_readl(adev, gdc_reg->dp_reg[intf].link_cfg0);
	value |= 0x1;
	dc_writel(adev, gdc_reg->dp_reg[intf].link_cfg0, value);
	msleep(50);

	return 0;
}

void ls2k3000_dp_pll_set(struct loonggpu_dc_crtc *crtc, int intf, struct dc_timing_info *timing)
{
	struct loonggpu_device *adev = crtc->dc->adev;
	dp_feature_t dp_param;
	bool ret;

	dp_aux_init(adev, intf);
	ret = dp_check_bandwidth(timing->clock, &dp_param);
	if (!ret)
		return;

	dp_phy_init(adev, dp_param, intf);
	dp_link_init(adev, dp_param, intf, timing);
	dp_soft_training(adev, dp_param, intf);
}

bool ls2k3000_dp_enable(struct loonggpu_dc_crtc *crtc, int intf, bool enable)
{
	return true;
}

void ls2k3000_dp_suspend(struct loonggpu_dc_crtc *crtc, int intf)
{
}

int ls2k3000_dp_resume(struct loonggpu_dc_crtc *crtc, int intf)
{
	return 0;
}

int ls2k3000_dp_init(struct loonggpu_dc_crtc *crtc, int intf)
{
	return 0;
}

int ls2k3000_dp_audio_init(struct loonggpu_dc_crtc *crtc, int intf)
{
	return 0;
}

int ls2k3000_dp_noaudio_init(struct loonggpu_dc_crtc *crtc, int intf)
{
	return 0;
}

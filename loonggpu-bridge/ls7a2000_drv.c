#include "loonggpu.h"
#include "loonggpu_dc.h"
#include "loonggpu_dc_reg.h"
#include "loonggpu_dc_vbios.h"
#include "loonggpu_dc_reg.h"
#include "bridge_phy.h"

static enum drm_connector_status ls7a2000_get_connect_status(struct loonggpu_bridge_phy *phy)
{
	struct loonggpu_device *adev = phy->adev;
	struct loonggpu_dc_crtc *crtc = adev->dc->link_info[phy->connector->index].crtc;
	enum drm_connector_status status = connector_status_disconnected;
	u32 reg_val = dc_readl(adev, gdc_reg->global_reg.hdmi_hp_stat);

	crtc->intf[0].connected = false;
	switch (phy->connector->index) {
	case 0:
		if (adev->vga_hpd_status == connector_status_unknown)
			status = connector_status_unknown;

		if (reg_val & 0x1) {
			status = connector_status_connected;
			crtc->intf[0].connected = true;
		} else if (status != adev->vga_hpd_status)
			status = connector_status_connected;
		break;
	case 1:
		if (reg_val & 0x2) {
			status = connector_status_connected;
			crtc->intf[0].connected = true;
		}
		break;
	}

	return status;
}

static void ls7a2000_hpd_init(struct loonggpu_bridge_phy *phy, struct loonggpu_connector* lconnector, bool has_ext_encoder)
{
	struct loonggpu_device *adev = phy->adev;
	struct connector_resource *connector_res = adev->dc->link_info[lconnector->connector_id].connector;

	if (has_ext_encoder) {
		if (lconnector->connector_id == 0) {
			lconnector->irq_source_i2c = DC_IRQ_SOURCE_I2C0;
			lconnector->irq_source_hpd = DC_IRQ_SOURCE_HPD_HDMI0_NULL;
		} else if (lconnector->connector_id == 1) {
			lconnector->irq_source_i2c = DC_IRQ_SOURCE_I2C1;
			lconnector->irq_source_hpd = DC_IRQ_SOURCE_HPD_HDMI1_NULL;
		}
	} else {
		if (lconnector->connector_id == 0) {
			lconnector->irq_source_i2c = DC_IRQ_SOURCE_I2C0;
			lconnector->irq_source_hpd = DC_IRQ_SOURCE_HPD_HDMI0;
			lconnector->irq_source_vga_hpd = DC_IRQ_SOURCE_HPD_VGA;
		} else if (lconnector->connector_id == 1) {
			lconnector->irq_source_i2c = DC_IRQ_SOURCE_I2C1;
			lconnector->irq_source_hpd = DC_IRQ_SOURCE_HPD_HDMI1;
		}
	}

	if (connector_res->type == DRM_MODE_CONNECTOR_VGA &&
	    connector_res->hotplug == IRQ)
		connector_res->hotplug = POLLING;

	switch (connector_res->hotplug) {
	case IRQ:
		lconnector->base.polled = DRM_CONNECTOR_POLL_HPD;
		break;
	case POLLING:
	default:
		lconnector->base.polled = DRM_CONNECTOR_POLL_CONNECT |
					  DRM_CONNECTOR_POLL_DISCONNECT;
		break;
	case FORCE_ON:
		lconnector->base.polled = 0;
		break;
	}
}

static struct bridge_phy_hpd_funcs ls7a2000_hpd_funcs = {
	.hpd_init = ls7a2000_hpd_init,
        .get_connect_status = ls7a2000_get_connect_status,
};

static enum drm_mode_status ls7a2000_mode_valid(struct drm_connector *connector,
					      struct drm_display_mode *mode)
{
	if (mode->hdisplay > 4096 ||
			mode->hdisplay == 1680 ||
			mode->hdisplay == 1440 ||
			mode->hdisplay % 8 ||
			mode->vdisplay > 2160 ||
			mode->vdisplay < 480)
		return MODE_BAD;

	if (mode->clock > 340000)
		return MODE_CLOCK_HIGH;

	return MODE_OK;
}

static const struct bridge_phy_cfg_funcs ls7a2000_cfg_funcs = {
        .mode_valid = ls7a2000_mode_valid,
};

int internal_bridge_ls7a2000_register(struct loonggpu_dc_bridge *dc_bridge)
{
        struct loonggpu_bridge_phy *ls7a2000_phy;

        ls7a2000_phy = bridge_phy_alloc(dc_bridge);
	ls7a2000_phy->cfg_funcs = &ls7a2000_cfg_funcs;
	ls7a2000_phy->hpd_funcs = &ls7a2000_hpd_funcs;
	
	dc_bridge->internal_bp = ls7a2000_phy;
	DRM_DEBUG_DRIVER("internal bridge phy register success!\n");

	return 0;
}

int bridge_phy_ls7a2000_init(struct loonggpu_dc_bridge *dc_bridge)
{
        struct loonggpu_bridge_phy *ls7a2000_phy;

        ls7a2000_phy = bridge_phy_alloc(dc_bridge);
	ls7a2000_phy->cfg_funcs = &ls7a2000_cfg_funcs;
	ls7a2000_phy->hpd_funcs = &ls7a2000_hpd_funcs;

	return bridge_phy_init(ls7a2000_phy);
}


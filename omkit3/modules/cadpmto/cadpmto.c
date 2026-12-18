/* CADPMTO: Caduceus's "Picture Mode stays open 30 s after the last input" (firmware/om5ii/pm_timeout.py, card_data_edits
 * pm_timeout_0..8 of the card-only loader) as an OMKit module. Not a release: OM-Emu and host tests
 * only, never on a camera.
 *
 * The module writes no firmware memory: it asks core's screen timeout service (API 21, omkit/patches/0001) for the
 * picture mode screen; the driver checks all nine places of E148 1.100 before it writes any, and the camera's own 8 s
 * come back if this module fails to start.
 *
 * Settings, [CADPMTO] in OMKIT.INI:
 *   timeout = 30     seconds the picture mode screen stays open after its last input, 1..32 (0 - the camera's own) */
#include "caddrv.h"

int module_init(const omk_api *api, omk_mod *self)
{
    int s, rc;
    u32 ms;

    const caddrv_ui *cad;

    if (api->version < OMK_API_VERSION || api->size < sizeof(*api))
        return 1;                           /* OMKit without the registry */
    OMK_MODULE_KIND(api, self);
    cad = caddrv_find(api, self);           /* the screen timeout is CADDRV's (caddrv.h) */
    if (!cad) {
        api->log(self, OMK_LOG_ERROR, "no CADDRV (OMKIT\\EXT\\CADDRV.OMX, [extensions] CADDRV = on): nothing to do");
        return 9;
    }
    s = api->cfg_int(self, "timeout", 30);
    if (s < 0 || s > 32) {
        api->log(self, OMK_LOG_WARN, "timeout = %d: not 0..32 seconds, 30", s);
        s = 30;
    }
    ms = (u32)s * 1000;
    if (ms > 32767)
        ms = 32767;                         /* the firmware's immediate is signed 16-bit */
    rc = cad->ui_timeout(self, OMK_UI_PICTMODE, ms);
    if (rc == -2) {
        api->log(self, OMK_LOG_WARN, "the picture mode screen's timer is not as expected on this firmware: nothing to do");
        return 2;                           /* unloaded: the camera keeps its own 8 s */
    }
    if (rc) {
        api->log(self, OMK_LOG_ERROR, "picture mode timeout refused, code %d", rc);
        return 3;
    }
    api->log(self, OMK_LOG_INFO, "picture mode stays open %d s after the last input%s", s, s ? "" : " (the camera's own)");
    return 0;
}

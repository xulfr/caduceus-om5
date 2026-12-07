/* CADND: Caduceus's Live ND32 / ND64 (roadmap phase 8; the legacy line's nd64.py and its flashed 1..6 list) as an
 * OMKit module, without a flashed schema: the camera's Live ND stays ND16 in its stored setting and menus, and core API
 * 31 (omkit/patches/0011) makes its shots ND32 or ND64; with core patch 0020 the shooting screen's Live ND mark reads
 * ND32 / ND64 too (core does it with the same call). Not camera-tested; Live ND does not run in OM-Emu.
 *
 * The module writes no firmware memory itself: core's driver checks the firmware code it uses first and the camera
 * keeps its own ND16 when it differs.
 *
 * Settings, [CADND] in OMKIT.INI:
 *   nd16 = 64     what Live ND16 shoots as: 16 (the camera's own), 32 or 64 */
#include "omk_api.h"

int module_init(const omk_api *api, omk_mod *self)
{
    int nd, rc;
    u32 step;

    if (api->version < OMK_API_VERSION || api->size < sizeof(*api))
        return 1;                           /* core without nd_ext */
    OMK_MODULE_KIND(api, self);
    nd = api->cfg_int(self, "nd16", 64);
    if (nd != 16 && nd != 32 && nd != 64) {
        api->log(self, OMK_LOG_WARN, "nd16 = %d: not 16, 32 or 64; 64", nd);
        nd = 64;
    }
    step = nd == 64 ? 6 : nd == 32 ? 5 : 0;
    if (!step) {
        api->log(self, OMK_LOG_INFO, "Live ND16 stays ND16");
        return 2;                           /* nothing to do: unloaded */
    }
    rc = api->nd_ext(self, step);
    if (rc == -3) {
        api->log(self, OMK_LOG_WARN, "Live ND32 / 64 not on this firmware: ND16 stays ND16");
        return 2;
    }
    if (rc) {
        api->log(self, OMK_LOG_ERROR, "Live ND refused, code %d", rc);
        return 3;
    }
    api->log(self, OMK_LOG_INFO, "Live ND16 shoots as ND%d (its menus still say ND16)", nd);
    return 0;
}

#ifndef __APP_VERSION_H__
#define __APP_VERSION_H__

#include "wing_variant.h"

#ifndef TOP_FLYING_WING_APP_FW_VERSION
#ifdef ABOX_MCU_GD32F105
#define WING_DEFAULT_BOARD "v1"
#else
#define WING_DEFAULT_BOARD "v2"
#endif
#define TOP_FLYING_WING_APP_FW_VERSION \
    "top-flying-wing-" WING_DEFAULT_VERSION "-" WING_OTA_PROJECT_TAG "-" WING_DEFAULT_BOARD
#endif
_Static_assert(sizeof(TOP_FLYING_WING_APP_FW_VERSION) <= 32U, "App version exceeds Boot State capacity");
#define TOP_FLYING_WING_APP_FW_VERSION_MARKER \
    "TOP_FLYING_WING_FW_VERSION=" TOP_FLYING_WING_APP_FW_VERSION

extern const char g_top_flying_wing_fw_version_marker[];
const char *TopFlyingWing_AppFwVersion(void);

#endif

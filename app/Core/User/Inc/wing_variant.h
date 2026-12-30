#ifndef WING_VARIANT_H
#define WING_VARIANT_H

/* CMake passes the literal project token. Unknown or missing tokens fail closed. */
#define WING_PROJECT_ID_zt 1
#define WING_PROJECT_ID_lj 2
#define WING_PROJECT_ID_(project) WING_PROJECT_ID_##project
#define WING_PROJECT_ID(project) WING_PROJECT_ID_(project)

#if WING_PROJECT_ID(TOP_WING_PROJECT) == WING_PROJECT_ID_zt
#define WING_FEATURE_POWER_CONTROL    1
#define WING_FEATURE_ANTI_PINCH       1
#define WING_FEATURE_ULTRASONIC       1
#define WING_FEATURE_AUTO_RESET       1
#define WING_FEATURE_LOWER_TRAVEL_250 1
#define WING_DEFAULT_OUT3_HIGH        0 /* STM32 only */
#define WING_ALLOW_PLAINTEXT_MQTT     0
#define WING_OTA_PROJECT_TAG          "zt"
#define WING_CAN_SESSION_MODE         "idle_limit_monitor"
#define WING_DEFAULT_VERSION          "1.1.36"
#elif WING_PROJECT_ID(TOP_WING_PROJECT) == WING_PROJECT_ID_lj
#define WING_FEATURE_POWER_CONTROL    0
#define WING_FEATURE_ANTI_PINCH       0
#define WING_FEATURE_ULTRASONIC       0
#define WING_FEATURE_AUTO_RESET       0
#define WING_FEATURE_LOWER_TRAVEL_250 0
#define WING_DEFAULT_OUT3_HIGH        1 /* STM32 only */
#define WING_ALLOW_PLAINTEXT_MQTT     1
#define WING_OTA_PROJECT_TAG          "lj"
#define WING_CAN_SESSION_MODE         "remote_only_idle_silent"
#define WING_DEFAULT_VERSION          "1.1.35"
#else
#error "TOP_WING_PROJECT must be zt or lj"
#endif

#ifndef TOP_WING_CAN_BUS
#define TOP_WING_CAN_BUS 2
#endif
#if TOP_WING_CAN_BUS != 2 && (TOP_WING_CAN_BUS != 1 || WING_FEATURE_ULTRASONIC)
#error "Invalid flying wing CAN bus for this project"
#endif

#endif

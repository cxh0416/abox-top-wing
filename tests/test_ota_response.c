#include <assert.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "app_log.h"
#include "app_version.h"
#include "abox_boot_v2.h"
#include "abox_mqtt_device_ca.h"
#include "board_config.h"
#include "boot_state.h"
#include "cJSON.h"
#include "mqtt_app.h"
#include "mqtt_app_int.h"
#include "ota_service.h"
#include "wing_controller.h"

static uint32_t fake_tick;
static BoardConfigStore_t info_config;
static unsigned mqtt_trial_scheduled;
static uint8_t maximal_info;
static uint8_t mqtt_ready;
static uint8_t ota_ready = 1U;
static uint8_t ota_busy;
static uint8_t ota_start_ok = 1U;
static uint8_t ota_install_ready;
static uint8_t ota_failed;
static uint32_t ota_error;
static uint16_t wing_request_code;

char g_mqtt_app_device_id[64];
char g_mqtt_app_heartbeat_topic[128];
char g_mqtt_app_ctrl_topic[128];
char g_mqtt_app_ctrl_resp_topic[128];
char g_mqtt_app_status_report_topic[128];
char g_mqtt_app_internal_config_topic[128];
char g_mqtt_app_internal_config_resp_topic[128];
char g_mqtt_app_internal_ota_topic[128];
char g_mqtt_app_internal_ota_resp_topic[128] = "/ota/resp";
char g_mqtt_app_log_topic[128];
uint32_t g_mqtt_app_last_hb_tick;
uint32_t g_mqtt_app_last_hb_ok_tick;
uint32_t g_mqtt_app_seq_no;
volatile uint8_t g_mqtt_app_hb_pending;
volatile uint8_t g_mqtt_app_resp_pending;
volatile uint8_t g_mqtt_app_resp_publish_active;
uint32_t g_mqtt_app_resp_pub_ok_seq;
uint32_t g_mqtt_app_resp_tick;
char g_mqtt_app_resp_topic[128];
char g_mqtt_app_resp_payload[MQTT_APP_JSON_BUF_SZ];
char g_mqtt_app_resp_request_id[65];
uint16_t g_mqtt_app_resp_code;
volatile uint8_t g_mqtt_app_ota_reset_pending;
uint32_t g_mqtt_app_ota_reset_tick;
uint32_t g_mqtt_app_ota_request_tick;

void MQTT_App_TestHandleConfig(const char* request_id, cJSON* params);
void MQTT_App_TestHandleOta(const char* request_id, cJSON* params);
uint8_t MQTT_App_TestOtaRequestState(void);
void MQTT_App_HandleCommandMessage(const char* topic, const char* payload);

uint32_t HAL_GetTick(void) { return fake_tick; }
uint8_t MQTT_App_IsMqttConfigTrialActive(void) { return 0U; }
uint8_t MQTT_Core_IsReady(void) { return mqtt_ready; }
uint8_t OtaService_IsReady(void) { return ota_ready; }
uint8_t OtaService_IsBusy(void) { return ota_busy; }
uint8_t OtaService_Start(const OtaServiceRequest_t* request)
{
    return (request && request->size == 1234U) ? ota_start_ok : 0U;
}
uint8_t OtaService_TakeInstallReady(void)
{
    uint8_t value = ota_install_ready;
    ota_install_ready = 0U;
    return value;
}
uint8_t OtaService_TakeFailure(uint32_t* error)
{
    uint8_t value = ota_failed;
    ota_failed = 0U;
    if (error) *error = ota_error;
    return value;
}

uint8_t TimeBase_FormatUtcMs(char* out, uint16_t out_sz)
{
    return (uint8_t)(snprintf(out, out_sz, "%s", maximal_info ? "1793251713000" : "0") > 0);
}
void AppLog_Printf(AppLogLevel_t level, const char* tag, const char* fmt, ...)
{
    (void)level; (void)tag; (void)fmt;
}
void AppLog_Clear(void) {}
uint16_t AppLog_Dump(char* out, uint16_t out_sz)
{
    if (out && out_sz) out[0] = '\0';
    return 0U;
}
uint8_t BoardConfig_HasMqttCredentials(void) { return info_config.mqtt_username[0] && info_config.mqtt_password[0]; }
const BoardConfigStore_t* BoardConfig_Get(void)
{
    return &info_config;
}
uint8_t BootState_Load(BootStateRecord_t* state) { (void)state; return 0U; }
int ABoxBootV2_DescriptorRead(ABoxBootV2Descriptor* descriptor) { if (maximal_info) { memset(descriptor,0,sizeof(*descriptor)); memset(descriptor->build_version,'b',sizeof(descriptor->build_version)-1); return 1; } return 0; }
int ABoxBootV2_DescriptorValid(const ABoxBootV2Descriptor* descriptor) { (void)descriptor; return maximal_info; }
const char* ABoxBootV2App_StableSeedSource(void) { return maximal_info ? "immutable_revision" : "none"; }
const char* TopFlyingWing_AppFwVersion(void) { return TOP_FLYING_WING_APP_FW_VERSION; }
const char* OtaService_Phase(void) { return "IDLE"; }
uint16_t MQTT_App_MqttTrialReply(const char* id,const char* vid,const char* host,
    uint16_t port,const char* user,const char* password)
{ (void)id;(void)vid;(void)host;(void)port;(void)user;(void)password;return 0U; }
uint8_t MQTT_App_ScheduleMqttConfigTrial(const char* request_id, const char* vid, const char* host, uint16_t port,
                                         const char* username, const char* password, uint8_t tls_enabled)
{
    assert(!strcmp(request_id, "ca-rename") && tls_enabled);
    assert(!strcmp(vid, "TFW-NEW") && !strcmp(host, info_config.mqtt_host) && port == info_config.mqtt_port);
    assert(!strcmp(username, info_config.mqtt_username) && !strcmp(password, info_config.mqtt_password));
    ++mqtt_trial_scheduled;
    return 1U;
}
const WingSnapshot* WingController_GetSnapshot(void)
{
    static WingSnapshot snapshot;
    return &snapshot;
}
const char* WingAction_Name(WingAction action) { (void)action; return "none"; }
const char* WingMotionState_Name(WingMotionState state) { (void)state; return "stopped"; }
const char* WingSafetyReason_Name(WingSafetyReason reason) { (void)reason; return ""; }
const char* WingEndpoint_Name(WingEndpoint endpoint) { (void)endpoint; return ""; }
const char* WingCanSession_Name(WingCanSession session) { (void)session; return "idle_silent"; }
const char* WingControlOwner_Name(WingControlOwner owner) { (void)owner; return "none"; }
const char* WingOperationPhase_Name(WingOperationPhase phase) { (void)phase; return "idle"; }
uint16_t WingController_Request(WingAction action, const char* request_id)
{
    (void)action; (void)request_id; return wing_request_code;
}
uint8_t WingController_TakeResult(WingControlResult* result) { (void)result; return 0U; }
uint8_t MqttRuntime_IsTlsActive(void) { return 0U; }
uint8_t TimeBase_IsTrusted(void) { return 0U; }
uint8_t MQTT_V4_StoreCanErase(void) { return 1U; }
void MQTT_V4_HandleResult(const WingControlResult* result) { (void)result; }
void MQTT_V4_HandleRequest(const char* text) { (void)text; }

static cJSON* ota_params(void)
{
    cJSON* params = cJSON_CreateObject();
    assert(params);
    cJSON_AddStringToObject(params, "url",
        "https://fw.abox.ntiov.com:20443/fw-revisions/top_flying_wing/"
        TOP_FLYING_WING_APP_FW_VERSION "/top_flying_wing_app.bin");
    cJSON_AddStringToObject(params, "version", TOP_FLYING_WING_APP_FW_VERSION);
    cJSON_AddNumberToObject(params, "size", 1234);
    cJSON_AddStringToObject(params, "crc32", "1234ABCD");
    return params;
}

static int response_code(void)
{
    cJSON* root = cJSON_Parse(g_mqtt_app_resp_payload);
    cJSON* data;
    cJSON* code;
    int value;
    assert(root);
    data = cJSON_GetObjectItem(root, "data");
    code = cJSON_GetObjectItem(data, "code");
    assert(cJSON_IsNumber(code));
    value = code->valueint;
    cJSON_Delete(root);
    return value;
}

static void test_device_ca_vid_request(void)
{
    static const struct {
        const char *host;
        uint16_t port;
        const char *username;
        const char *password;
        int code;
    } cases[] = {
        {ABOX_MQTT_DEVICE_PRIMARY_HOST, ABOX_MQTT_DEVICE_PORT, "fixture-user", "fixture-pass", 202},
        {ABOX_MQTT_DEVICE_HOST, ABOX_MQTT_DEVICE_PORT, "fixture-user", "fixture-pass", 4001},
        {ABOX_MQTT_DEVICE_PRIMARY_HOST, ABOX_MQTT_DEVICE_PORT + 1U, "fixture-user", "fixture-pass", 4001},
        {ABOX_MQTT_DEVICE_PRIMARY_HOST, ABOX_MQTT_DEVICE_PORT, "other-user", "fixture-pass", 4001},
        {ABOX_MQTT_DEVICE_PRIMARY_HOST, ABOX_MQTT_DEVICE_PORT, "fixture-user", "other-pass", 4001},
    };

    strcpy(info_config.vid, "TFW-OLD");
    strcpy(info_config.mqtt_host, ABOX_MQTT_DEVICE_PRIMARY_HOST);
    info_config.mqtt_port = ABOX_MQTT_DEVICE_PORT;
    info_config.flags = BOARD_CONFIG_FLAG_MQTT_TLS;
    strcpy(info_config.mqtt_username, "fixture-user");
    strcpy(info_config.mqtt_password, "fixture-pass");

    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        MQTT_App_ResetResponseState();
        cJSON* params = cJSON_CreateObject();
        assert(params);
        cJSON_AddStringToObject(params, "action", "set_mqtt");
        cJSON_AddStringToObject(params, "mqttCaProfile", ABOX_MQTT_DEVICE_CA_PROFILE);
        cJSON_AddBoolToObject(params, "tlsEnabled", 1);
        cJSON_AddNumberToObject(params, "tlsProfileId", 0);
        cJSON_AddStringToObject(params, "vid", "TFW-NEW");
        cJSON_AddStringToObject(params, "host", cases[i].host);
        cJSON_AddNumberToObject(params, "port", cases[i].port);
        cJSON_AddStringToObject(params, "username", cases[i].username);
        cJSON_AddStringToObject(params, "password", cases[i].password);
        MQTT_App_TestHandleConfig("ca-rename", params);
        cJSON_Delete(params);
        assert(response_code() == cases[i].code);
        assert(mqtt_trial_scheduled == 1U);
        assert(!strcmp(info_config.vid, "TFW-OLD"));
    }
    memset(&info_config, 0, sizeof(info_config));
}

int main(void)
{
    test_device_ca_vid_request();
    MQTT_App_ResetResponseState();
    cJSON* info_params=cJSON_CreateObject(); cJSON_AddStringToObject(info_params,"action","get_info");
    MQTT_App_TestHandleConfig("info",info_params);
    assert(response_code()==200U);
    cJSON* normal=cJSON_Parse(g_mqtt_app_resp_payload);
    cJSON* result=cJSON_GetObjectItem(cJSON_GetObjectItem(normal,"data"),"result");
    assert(!strcmp(cJSON_GetObjectItem(result,"product")->valuestring,"top_flying_wing"));
    assert(!strcmp(cJSON_GetObjectItem(result,"otaCaProfile")->valuestring,"device-ota-rsa-v1"));
    cJSON_Delete(normal);
    MQTT_App_ResetResponseState();
    char long_request[65]; memset(long_request,'r',64); long_request[64]=0;
    memset(info_config.vid,'V',sizeof(info_config.vid)-1);
    memset(info_config.mqtt_host,'a',sizeof(info_config.mqtt_host)-1);
    info_config.mqtt_port=65535;
    maximal_info=1;
    MQTT_App_TestHandleConfig(long_request,info_params); cJSON_Delete(info_params);
    printf("get_info length=%u code=%u\n",(unsigned)strlen(g_mqtt_app_resp_payload),(unsigned)g_mqtt_app_resp_code);
    assert(response_code()==200U && strlen(g_mqtt_app_resp_payload)<=1024U);
    cJSON* info_root=cJSON_Parse(g_mqtt_app_resp_payload);
    cJSON* data=cJSON_GetObjectItem(info_root,"data");
    assert(!strcmp(cJSON_GetObjectItem(data,"product")->valuestring,"top_flying_wing"));
    assert(!strcmp(cJSON_GetObjectItem(data,"requestId")->valuestring,long_request));
    cJSON* info=cJSON_GetObjectItem(cJSON_GetObjectItem(info_root,"data"),"result");
    assert(cJSON_IsBool(cJSON_GetObjectItem(info,"mqttTlsActive")));
    assert(!strcmp(cJSON_GetObjectItem(info,"otaCaProfile")->valuestring,"device-ota-rsa-v1"));
    assert(cJSON_GetObjectItem(cJSON_GetObjectItem(info,"maintenanceProtocols"),"mqttConfigTransaction")->valueint==1);
    cJSON_Delete(info_root);
    MQTT_App_ResetResponseState();
    info_params = cJSON_CreateObject();
    cJSON_AddStringToObject(info_params,"action","get_info");
    cJSON_AddStringToObject(info_params,"view","mqtt");
    MQTT_App_TestHandleConfig(long_request,info_params);
    cJSON_Delete(info_params);
    assert(response_code()==200U && strlen(g_mqtt_app_resp_payload)<=1024U);
    info_root=cJSON_Parse(g_mqtt_app_resp_payload);
    info=cJSON_GetObjectItem(cJSON_GetObjectItem(info_root,"data"),"result");
    assert(!strcmp(cJSON_GetObjectItem(info,"mqttCaProfile")->valuestring,"broker-rsa-v1"));
    assert(!strcmp(cJSON_GetObjectItem(info,"mqttDeviceCaHost")->valuestring,"mqtt.abox.ntiov.com"));
    assert(cJSON_GetObjectItem(cJSON_GetObjectItem(info,"maintenanceProtocols"),"mqttConfigTransaction")->valueint==1);
    assert(cJSON_IsString(cJSON_GetObjectItem(info,"mqttUsername")));
    cJSON_Delete(info_root); maximal_info=0;

    cJSON* params;

    MQTT_App_ResetResponseState();
    params = ota_params();
    fake_tick = 100U;
    MQTT_App_TestHandleOta("ota-ok", params);
    cJSON_Delete(params);
    assert(MQTT_App_TestOtaRequestState() == 1U);
    assert(!g_mqtt_app_resp_pending);

    ota_install_ready = 1U;
    mqtt_ready = 0U;
    MQTT_App_HandleOtaServiceTask();
    assert(MQTT_App_TestOtaRequestState() == 2U);
    assert(!g_mqtt_app_resp_pending);

    fake_tick = 250U;
    mqtt_ready = 1U;
    MQTT_App_HandleOtaServiceTask();
    assert(MQTT_App_TestOtaRequestState() == 0U);
    assert(g_mqtt_app_resp_pending);
    assert(g_mqtt_app_ota_reset_pending);
    assert(g_mqtt_app_ota_request_tick == 250U);
    assert(response_code() == 200);

    MQTT_App_ResetResponseState();
    g_mqtt_app_ota_reset_pending = 0U;
    params = ota_params();
    MQTT_App_TestHandleOta("ota-fail", params);
    cJSON_Delete(params);
    ota_error = 77U;
    ota_failed = 1U;
    mqtt_ready = 0U;
    MQTT_App_HandleOtaServiceTask();
    assert(!g_mqtt_app_resp_pending);
    mqtt_ready = 1U;
    MQTT_App_HandleOtaServiceTask();
    assert(g_mqtt_app_resp_pending);
    assert(!g_mqtt_app_ota_reset_pending);
    assert(response_code() == 500);
    assert(strstr(g_mqtt_app_resp_payload, "\"error\":77"));
    return 0;
}

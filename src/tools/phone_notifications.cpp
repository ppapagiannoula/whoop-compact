#include "phone_notifications.h"

#include <Arduino.h>
#include <esp_bt.h>
#include <esp_bt_main.h>
#include <esp_gap_ble_api.h>
#include <esp_gattc_api.h>
#include <esp_gatt_defs.h>
#include <esp_gatt_common_api.h>
#include <esp_timer.h>
#include <cstring>

#include "events.h"

static constexpr uint16_t APP_ID = 0;
static constexpr uint16_t INVALID_HANDLE = 0;
static constexpr size_t ANCS_BUFFER_SIZE = 512;
static constexpr size_t PENDING_UID_COUNT = 8;
static constexpr char DEVICE_NAME[] = "WOOHP COMPACT";
static constexpr uint8_t ANCS_EVENT_ADDED = 0;
static constexpr uint8_t ANCS_EVENT_MODIFIED = 1;
static constexpr uint8_t ANCS_EVENT_REMOVED = 2;
static constexpr uint8_t ANCS_COMMAND_GET_NOTIFICATION_ATTRIBUTES = 0;
static constexpr uint8_t ANCS_COMMAND_GET_APP_ATTRIBUTES = 1;
static constexpr uint8_t ANCS_ATTRIBUTE_APP_IDENTIFIER = 0;
static constexpr uint8_t ANCS_ATTRIBUTE_TITLE = 1;
static constexpr uint8_t ANCS_ATTRIBUTE_SUBTITLE = 2;
static constexpr uint8_t ANCS_ATTRIBUTE_MESSAGE = 3;
static constexpr uint8_t ANCS_APP_ATTRIBUTE_DISPLAY_NAME = 0;

static const uint8_t ANCS_SERVICE_UUID[16] = {
    0xD0, 0x00, 0x2D, 0x12, 0x1E, 0x4B, 0x0F, 0xA4,
    0x99, 0x4E, 0xCE, 0xB5, 0x31, 0xF4, 0x05, 0x79};
static const uint8_t NOTIFICATION_SOURCE_UUID[16] = {
    0xBD, 0x1D, 0xA2, 0x99, 0xE6, 0x25, 0x58, 0x8C,
    0xD9, 0x42, 0x01, 0x63, 0x0D, 0x12, 0xBF, 0x9F};
static const uint8_t CONTROL_POINT_UUID[16] = {
    0xD9, 0xD9, 0xAA, 0xFD, 0xBD, 0x9B, 0x21, 0x98,
    0xA8, 0x49, 0xE1, 0x45, 0xF3, 0xD8, 0xD1, 0x69};
static const uint8_t DATA_SOURCE_UUID[16] = {
    0xFB, 0x7B, 0x7C, 0xCE, 0x6A, 0xB3, 0x44, 0xBE,
    0xB5, 0x4B, 0xD6, 0x24, 0xE9, 0xC6, 0xEA, 0x22};
static const uint8_t HID_SERVICE_UUID[16] = {
    0xFB, 0x34, 0x9B, 0x5F, 0x80, 0x00, 0x00, 0x80,
    0x00, 0x10, 0x00, 0x00, 0x12, 0x18, 0x00, 0x00};

static esp_ble_adv_data_t advertisingData = {
    .set_scan_rsp = false,
    .include_name = false,
    .include_txpower = false,
    .min_interval = 0x0006,
    .max_interval = 0x0010,
    .appearance = ESP_BLE_APPEARANCE_GENERIC_HID,
    .manufacturer_len = 0,
    .p_manufacturer_data = nullptr,
    .service_data_len = 0,
    .p_service_data = nullptr,
    .service_uuid_len = sizeof(HID_SERVICE_UUID),
    .p_service_uuid = const_cast<uint8_t *>(HID_SERVICE_UUID),
    .flag = ESP_BLE_ADV_FLAG_GEN_DISC | ESP_BLE_ADV_FLAG_BREDR_NOT_SPT};

static esp_ble_adv_data_t scanResponseData = {
    .set_scan_rsp = true,
    .include_name = true,
    .include_txpower = false,
    .manufacturer_len = 0,
    .p_manufacturer_data = nullptr};

static esp_ble_adv_params_t advertisingParameters = {
    .adv_int_min = 0x0100,
    .adv_int_max = 0x0100,
    .adv_type = ADV_TYPE_IND,
    .own_addr_type = BLE_ADDR_TYPE_RPA_PUBLIC,
    .channel_map = ADV_CHNL_ALL,
    .adv_filter_policy = ADV_FILTER_ALLOW_SCAN_ANY_CON_ANY};

struct AncsProfile
{
  esp_gatt_if_t gattcIf = ESP_GATT_IF_NONE;
  uint16_t connectionId = 0;
  uint16_t serviceStart = 0;
  uint16_t serviceEnd = 0;
  uint16_t notificationSource = INVALID_HANDLE;
  uint16_t controlPoint = INVALID_HANDLE;
  uint16_t dataSource = INVALID_HANDLE;
  esp_bd_addr_t remoteAddress{};
};

static AncsProfile profile;
static uint8_t advertisingConfigPending = 0;
static bool serviceFound = false;
static uint8_t notificationSubscriptions = 0;
static uint16_t notificationSourceCccd = INVALID_HANDLE;
static uint16_t dataSourceCccd = INVALID_HANDLE;
static PhoneLinkState linkState = PHONE_BLE_DISABLED;
static PhoneNotification latestNotification{};
static PhoneNotification notificationHistory[PHONE_NOTIFICATION_HISTORY_SIZE]{};
static int notificationHistoryCount = 0;
static int notificationHistoryOffset = 0;
static portMUX_TYPE phoneMux = portMUX_INITIALIZER_UNLOCKED;

static uint8_t dataBuffer[ANCS_BUFFER_SIZE];
static size_t dataBufferLength = 0;
static unsigned long lastDataFragmentAt = 0;
struct PendingNotification
{
  uint32_t uid;
  uint8_t category;
};
static PendingNotification pendingNotifications[PENDING_UID_COUNT];
static size_t pendingUidHead = 0;
static size_t pendingUidCount = 0;
static uint32_t activeUid = 0;
static uint8_t activeCategory = 0;
static bool attributeRequestActive = false;
static bool activeAppNameRequest = false;
static bool appNameRequestPending = false;
static uint32_t appNameRequestUid = 0;
static char pendingAppIdentifier[96] = {};

static int findHistoryIndex(uint32_t uid)
{
  for (int i = 0; i < notificationHistoryCount; i++)
  {
    if (notificationHistory[i].uid == uid)
      return i;
  }
  return -1;
}

static void upsertHistoryEntry(const PhoneNotification &notification)
{
  int existingIndex = findHistoryIndex(notification.uid);
  if (existingIndex >= 0)
  {
    for (int i = existingIndex; i > 0; i--)
      notificationHistory[i] = notificationHistory[i - 1];
  }
  else
  {
    int last = min(notificationHistoryCount, PHONE_NOTIFICATION_HISTORY_SIZE - 1);
    for (int i = last; i > 0; i--)
      notificationHistory[i] = notificationHistory[i - 1];
    if (notificationHistoryCount < PHONE_NOTIFICATION_HISTORY_SIZE)
      notificationHistoryCount++;
  }
  notificationHistory[0] = notification;
  latestNotification = notification;
  notificationHistoryOffset = 0;
}

static bool removeHistoryEntry(uint32_t uid)
{
  int index = findHistoryIndex(uid);
  if (index < 0)
    return false;

  for (int i = index; i < notificationHistoryCount - 1; i++)
    notificationHistory[i] = notificationHistory[i + 1];
  notificationHistoryCount--;
  if (notificationHistoryOffset > max(0, notificationHistoryCount - PHONE_NOTIFICATION_PAGE_SIZE))
    notificationHistoryOffset = max(0, notificationHistoryCount - PHONE_NOTIFICATION_PAGE_SIZE);
  latestNotification = notificationHistoryCount > 0 ? notificationHistory[0] : PhoneNotification{};
  return true;
}

static void postPhoneUpdate()
{
  UiEvent event = {UI_EVENT_PHONE_UPDATED, 0, 0, 0, 0, 0};
  postUiEvent(event);
}

static void postPhoneNotification()
{
  UiEvent event = {UI_EVENT_PHONE_NOTIFICATION, 0, 0, 0, 0, 0};
  postUiEvent(event);
}

static void setLinkState(PhoneLinkState state)
{
  bool changed;
  portENTER_CRITICAL(&phoneMux);
  changed = linkState != state;
  linkState = state;
  portEXIT_CRITICAL(&phoneMux);
  if (changed)
    postPhoneUpdate();
}

PhoneLinkState getPhoneLinkState()
{
  portENTER_CRITICAL(&phoneMux);
  PhoneLinkState state = linkState;
  portEXIT_CRITICAL(&phoneMux);
  return state;
}

void getLatestPhoneNotification(PhoneNotification &notification)
{
  portENTER_CRITICAL(&phoneMux);
  notification = latestNotification;
  portEXIT_CRITICAL(&phoneMux);
}

int getPhoneNotificationCount()
{
  portENTER_CRITICAL(&phoneMux);
  int count = notificationHistoryCount;
  portEXIT_CRITICAL(&phoneMux);
  return count;
}

void getPhoneNotificationAt(int index, PhoneNotification &notification)
{
  portENTER_CRITICAL(&phoneMux);
  int historyIndex = notificationHistoryOffset + index;
  if (index < 0 || historyIndex >= notificationHistoryCount)
    notification = {};
  else
    notification = notificationHistory[historyIndex];
  portEXIT_CRITICAL(&phoneMux);
}

int getPhoneNotificationOffset()
{
  portENTER_CRITICAL(&phoneMux);
  int offset = notificationHistoryOffset;
  portEXIT_CRITICAL(&phoneMux);
  return offset;
}

void scrollPhoneNotifications(int pages)
{
  portENTER_CRITICAL(&phoneMux);
  int maxOffset = max(0, notificationHistoryCount - PHONE_NOTIFICATION_PAGE_SIZE);
  notificationHistoryOffset = constrain(
      notificationHistoryOffset + pages * PHONE_NOTIFICATION_PAGE_SIZE, 0, maxOffset);
  portEXIT_CRITICAL(&phoneMux);
}

void clearPhoneNotifications()
{
  portENTER_CRITICAL(&phoneMux);
  memset(notificationHistory, 0, sizeof(notificationHistory));
  notificationHistoryCount = 0;
  notificationHistoryOffset = 0;
  latestNotification = {};
  portEXIT_CRITICAL(&phoneMux);
  postPhoneUpdate();
}

static void clearAncsSession()
{
  profile.serviceStart = 0;
  profile.serviceEnd = 0;
  profile.notificationSource = INVALID_HANDLE;
  profile.controlPoint = INVALID_HANDLE;
  profile.dataSource = INVALID_HANDLE;
  notificationSubscriptions = 0;
  notificationSourceCccd = INVALID_HANDLE;
  dataSourceCccd = INVALID_HANDLE;
  serviceFound = false;

  portENTER_CRITICAL(&phoneMux);
  dataBufferLength = 0;
  pendingUidHead = 0;
  pendingUidCount = 0;
  activeUid = 0;
  activeCategory = 0;
  attributeRequestActive = false;
  activeAppNameRequest = false;
  appNameRequestPending = false;
  pendingAppIdentifier[0] = '\0';
  portEXIT_CRITICAL(&phoneMux);
}

static void startAdvertising()
{
  esp_err_t result = esp_ble_gap_start_advertising(&advertisingParameters);
  if (result != ESP_OK)
    Serial.printf("Phone BLE: advertising failed (%d)\n", result);
  else
    setLinkState(PHONE_ADVERTISING);
}

static bool uuidMatches(const esp_bt_uuid_t &uuid, const uint8_t expected[16])
{
  return uuid.len == ESP_UUID_LEN_128 &&
         memcmp(uuid.uuid.uuid128, expected, 16) == 0;
}

static void enableNotifications(uint16_t valueHandle)
{
  uint16_t count = 0;
  esp_gatt_status_t result = esp_ble_gattc_get_attr_count(
      profile.gattcIf, profile.connectionId, ESP_GATT_DB_DESCRIPTOR,
      profile.serviceStart, profile.serviceEnd, valueHandle, &count);
  if (result != ESP_GATT_OK || count == 0)
    return;

  auto *descriptors = static_cast<esp_gattc_descr_elem_t *>(
      malloc(sizeof(esp_gattc_descr_elem_t) * count));
  if (descriptors == nullptr)
    return;

  result = esp_ble_gattc_get_all_descr(
      profile.gattcIf, profile.connectionId, valueHandle,
      descriptors, &count, 0);
  if (result == ESP_GATT_OK)
  {
    for (uint16_t i = 0; i < count; i++)
    {
      if (descriptors[i].uuid.len == ESP_UUID_LEN_16 &&
          descriptors[i].uuid.uuid.uuid16 == ESP_GATT_UUID_CHAR_CLIENT_CONFIG)
      {
        if (valueHandle == profile.notificationSource)
          notificationSourceCccd = descriptors[i].handle;
        else if (valueHandle == profile.dataSource)
          dataSourceCccd = descriptors[i].handle;

        const uint8_t enabled[2] = {0x01, 0x00};
        esp_ble_gattc_write_char_descr(
            profile.gattcIf, profile.connectionId, descriptors[i].handle,
            sizeof(enabled), const_cast<uint8_t *>(enabled),
            ESP_GATT_WRITE_TYPE_RSP, ESP_GATT_AUTH_REQ_NONE);
        break;
      }
    }
  }
  free(descriptors);
}

static void findAncsCharacteristics()
{
  uint16_t count = 0;
  esp_gatt_status_t result = esp_ble_gattc_get_attr_count(
      profile.gattcIf, profile.connectionId, ESP_GATT_DB_CHARACTERISTIC,
      profile.serviceStart, profile.serviceEnd, INVALID_HANDLE, &count);
  if (result != ESP_GATT_OK || count == 0)
    return;

  auto *characteristics = static_cast<esp_gattc_char_elem_t *>(
      malloc(sizeof(esp_gattc_char_elem_t) * count));
  if (characteristics == nullptr)
    return;

  result = esp_ble_gattc_get_all_char(
      profile.gattcIf, profile.connectionId, profile.serviceStart,
      profile.serviceEnd, characteristics, &count, 0);
  if (result == ESP_GATT_OK)
  {
    for (uint16_t i = 0; i < count; i++)
    {
      const esp_bt_uuid_t &uuid = characteristics[i].uuid;
      if ((characteristics[i].properties & ESP_GATT_CHAR_PROP_BIT_NOTIFY) &&
          uuidMatches(uuid, NOTIFICATION_SOURCE_UUID))
      {
        profile.notificationSource = characteristics[i].char_handle;
        esp_ble_gattc_register_for_notify(
            profile.gattcIf, profile.remoteAddress, profile.notificationSource);
      }
      else if ((characteristics[i].properties & ESP_GATT_CHAR_PROP_BIT_NOTIFY) &&
               uuidMatches(uuid, DATA_SOURCE_UUID))
      {
        profile.dataSource = characteristics[i].char_handle;
        esp_ble_gattc_register_for_notify(
            profile.gattcIf, profile.remoteAddress, profile.dataSource);
      }
      else if ((characteristics[i].properties & ESP_GATT_CHAR_PROP_BIT_WRITE) &&
               uuidMatches(uuid, CONTROL_POINT_UUID))
      {
        profile.controlPoint = characteristics[i].char_handle;
      }
    }
  }
  free(characteristics);
}

static void requestAncsService()
{
  esp_bt_uuid_t uuid{};
  uuid.len = ESP_UUID_LEN_128;
  memcpy(uuid.uuid.uuid128, ANCS_SERVICE_UUID, sizeof(ANCS_SERVICE_UUID));
  esp_ble_gattc_search_service(profile.gattcIf, profile.connectionId, &uuid);
}

static void gapEventHandler(esp_gap_ble_cb_event_t event,
                            esp_ble_gap_cb_param_t *param)
{
  switch (event)
  {
  case ESP_GAP_BLE_ADV_DATA_SET_COMPLETE_EVT:
    advertisingConfigPending &= ~1;
    if (advertisingConfigPending == 0)
      startAdvertising();
    break;
  case ESP_GAP_BLE_SCAN_RSP_DATA_SET_COMPLETE_EVT:
    advertisingConfigPending &= ~2;
    if (advertisingConfigPending == 0)
      startAdvertising();
    break;
  case ESP_GAP_BLE_SET_LOCAL_PRIVACY_COMPLETE_EVT:
    if (param->local_privacy_cmpl.status != ESP_BT_STATUS_SUCCESS)
      return;
    advertisingConfigPending = 3;
    esp_ble_gap_config_adv_data(&advertisingData);
    esp_ble_gap_config_adv_data(&scanResponseData);
    break;
  case ESP_GAP_BLE_SEC_REQ_EVT:
    esp_ble_gap_security_rsp(param->ble_security.ble_req.bd_addr, true);
    break;
  case ESP_GAP_BLE_AUTH_CMPL_EVT:
    if (!param->ble_security.auth_cmpl.success)
      Serial.printf("Phone BLE: pairing failed (0x%x)\n",
                    param->ble_security.auth_cmpl.fail_reason);
    break;
  default:
    break;
  }
}

static void gattProfileEventHandler(esp_gattc_cb_event_t event,
                                    esp_gatt_if_t gattcIf,
                                    esp_ble_gattc_cb_param_t *param)
{
  switch (event)
  {
  case ESP_GATTC_REG_EVT:
    if (param->reg.status != ESP_GATT_OK)
      return;
    profile.gattcIf = gattcIf;
    esp_ble_gap_set_device_name(DEVICE_NAME);
    esp_ble_gap_config_local_privacy(true);
    break;
  case ESP_GATTC_CONNECT_EVT:
    memcpy(profile.remoteAddress, param->connect.remote_bda, sizeof(esp_bd_addr_t));
    esp_ble_gattc_open(gattcIf, profile.remoteAddress, BLE_ADDR_TYPE_RANDOM, true);
    break;
  case ESP_GATTC_OPEN_EVT:
    if (param->open.status != ESP_GATT_OK)
      return;
    profile.connectionId = param->open.conn_id;
    setLinkState(PHONE_CONNECTED);
    esp_ble_set_encryption(param->open.remote_bda, ESP_BLE_SEC_ENCRYPT_MITM);
    esp_ble_gattc_send_mtu_req(gattcIf, profile.connectionId);
    break;
  case ESP_GATTC_CFG_MTU_EVT:
    if (param->cfg_mtu.status == ESP_GATT_OK)
      requestAncsService();
    break;
  case ESP_GATTC_SEARCH_RES_EVT:
    if (uuidMatches(param->search_res.srvc_id.uuid, ANCS_SERVICE_UUID))
    {
      profile.serviceStart = param->search_res.start_handle;
      profile.serviceEnd = param->search_res.end_handle;
      serviceFound = true;
      Serial.println("Phone BLE: ANCS service found");
    }
    break;
  case ESP_GATTC_SEARCH_CMPL_EVT:
    if (param->search_cmpl.status == ESP_GATT_OK && serviceFound)
      findAncsCharacteristics();
    else
      Serial.println("Phone BLE: ANCS service not available yet");
    break;
  case ESP_GATTC_REG_FOR_NOTIFY_EVT:
    if (param->reg_for_notify.status == ESP_GATT_OK)
      enableNotifications(param->reg_for_notify.handle);
    break;
  case ESP_GATTC_WRITE_DESCR_EVT:
    if (param->write.status != ESP_GATT_OK)
      break;
    if (param->write.handle == notificationSourceCccd)
      notificationSubscriptions |= 1;
    else if (param->write.handle == dataSourceCccd)
      notificationSubscriptions |= 2;
    if (notificationSubscriptions == 3)
    {
      setLinkState(PHONE_READY);
      Serial.println("Phone BLE: notification subscriptions ready");
    }
    break;
  case ESP_GATTC_NOTIFY_EVT:
    if (param->notify.handle == profile.notificationSource && param->notify.value_len >= 8)
    {
      const uint8_t *value = param->notify.value;
      if (value[0] == ANCS_EVENT_ADDED || value[0] == ANCS_EVENT_MODIFIED)
      {
        uint32_t uid = (uint32_t)value[4] |
                       ((uint32_t)value[5] << 8) |
                       ((uint32_t)value[6] << 16) |
                       ((uint32_t)value[7] << 24);
        portENTER_CRITICAL(&phoneMux);
        if (pendingUidCount < PENDING_UID_COUNT)
        {
          size_t tail = (pendingUidHead + pendingUidCount) % PENDING_UID_COUNT;
          pendingNotifications[tail] = {uid, value[2]};
          pendingUidCount++;
        }
        portEXIT_CRITICAL(&phoneMux);
        Serial.printf("Phone BLE: notification event=%u category=%u\n", value[0], value[2]);
      }
      else if (value[0] == ANCS_EVENT_REMOVED)
      {
        uint32_t uid = (uint32_t)value[4] |
                       ((uint32_t)value[5] << 8) |
                       ((uint32_t)value[6] << 16) |
                       ((uint32_t)value[7] << 24);
        portENTER_CRITICAL(&phoneMux);
        bool removed = removeHistoryEntry(uid);
        portEXIT_CRITICAL(&phoneMux);
        if (removed)
          postPhoneUpdate();
      }
    }
    else if (param->notify.handle == profile.dataSource)
    {
      portENTER_CRITICAL(&phoneMux);
      size_t available = ANCS_BUFFER_SIZE - dataBufferLength;
      size_t copyLength = min((size_t)param->notify.value_len, available);
      memcpy(dataBuffer + dataBufferLength, param->notify.value, copyLength);
      dataBufferLength += copyLength;
      lastDataFragmentAt = millis();
      portEXIT_CRITICAL(&phoneMux);
    }
    break;
  case ESP_GATTC_WRITE_CHAR_EVT:
    if (param->write.status != ESP_GATT_OK)
    {
      portENTER_CRITICAL(&phoneMux);
      attributeRequestActive = false;
      portEXIT_CRITICAL(&phoneMux);
    }
    break;
  case ESP_GATTC_DISCONNECT_EVT:
    clearAncsSession();
    setLinkState(PHONE_ADVERTISING);
    startAdvertising();
    break;
  default:
    break;
  }
}

static void gattClientEventHandler(esp_gattc_cb_event_t event,
                                   esp_gatt_if_t gattcIf,
                                   esp_ble_gattc_cb_param_t *param)
{
  if (event == ESP_GATTC_REG_EVT && param->reg.status == ESP_GATT_OK)
    profile.gattcIf = gattcIf;
  if (gattcIf == ESP_GATT_IF_NONE || gattcIf == profile.gattcIf)
    gattProfileEventHandler(event, gattcIf, param);
}

void startPhoneNotifications()
{
  esp_bt_controller_config_t controllerConfig = BT_CONTROLLER_INIT_CONFIG_DEFAULT();
  esp_err_t result = esp_bt_controller_init(&controllerConfig);
  if (result != ESP_OK && result != ESP_ERR_INVALID_STATE)
  {
    Serial.printf("Phone BLE: controller init failed (%d)\n", result);
    return;
  }

  if (esp_bt_controller_get_status() == ESP_BT_CONTROLLER_STATUS_INITED)
  {
    result = esp_bt_controller_enable(ESP_BT_MODE_BLE);
    if (result != ESP_OK && result != ESP_ERR_INVALID_STATE)
    {
      Serial.printf("Phone BLE: controller enable failed (%d)\n", result);
      return;
    }
  }

  result = esp_bluedroid_init();
  if (result != ESP_OK && result != ESP_ERR_INVALID_STATE)
  {
    Serial.printf("Phone BLE: host init failed (%d)\n", result);
    return;
  }
  result = esp_bluedroid_enable();
  if (result != ESP_OK && result != ESP_ERR_INVALID_STATE)
  {
    Serial.printf("Phone BLE: host enable failed (%d)\n", result);
    return;
  }

  if (esp_ble_gattc_register_callback(gattClientEventHandler) != ESP_OK ||
      esp_ble_gap_register_callback(gapEventHandler) != ESP_OK ||
      esp_ble_gattc_app_register(APP_ID) != ESP_OK)
  {
    Serial.println("Phone BLE: callback registration failed");
    return;
  }

  esp_ble_gatt_set_local_mtu(247);

  esp_ble_auth_req_t authMode = ESP_LE_AUTH_REQ_SC_MITM_BOND;
  esp_ble_io_cap_t ioCapability = ESP_IO_CAP_NONE;
  uint8_t keySize = 16;
  uint8_t keyMask = ESP_BLE_ENC_KEY_MASK | ESP_BLE_ID_KEY_MASK;
  esp_ble_gap_set_security_param(ESP_BLE_SM_AUTHEN_REQ_MODE, &authMode, sizeof(authMode));
  esp_ble_gap_set_security_param(ESP_BLE_SM_IOCAP_MODE, &ioCapability, sizeof(ioCapability));
  esp_ble_gap_set_security_param(ESP_BLE_SM_MAX_KEY_SIZE, &keySize, sizeof(keySize));
  esp_ble_gap_set_security_param(ESP_BLE_SM_SET_INIT_KEY, &keyMask, sizeof(keyMask));
  esp_ble_gap_set_security_param(ESP_BLE_SM_SET_RSP_KEY, &keyMask, sizeof(keyMask));

  setLinkState(PHONE_ADVERTISING);
  Serial.println("Phone BLE: advertising as WOOHP COMPACT");
}

static bool requestNextNotification()
{
  uint32_t uid;
  uint16_t controlPoint;
  uint16_t connectionId;
  esp_gatt_if_t gattcIf;
  bool requestAppName;
  char appIdentifier[sizeof(pendingAppIdentifier)] = {};

  portENTER_CRITICAL(&phoneMux);
  if (attributeRequestActive || profile.controlPoint == INVALID_HANDLE ||
      (!appNameRequestPending && pendingUidCount == 0))
  {
    portEXIT_CRITICAL(&phoneMux);
    return false;
  }
  requestAppName = appNameRequestPending;
  if (requestAppName)
  {
    uid = appNameRequestUid;
    strncpy(appIdentifier, pendingAppIdentifier, sizeof(appIdentifier) - 1);
    appNameRequestPending = false;
  }
  else
  {
    PendingNotification pending = pendingNotifications[pendingUidHead];
    uid = pending.uid;
    activeCategory = pending.category;
    pendingUidHead = (pendingUidHead + 1) % PENDING_UID_COUNT;
    pendingUidCount--;
  }
  activeUid = uid;
  activeAppNameRequest = requestAppName;
  attributeRequestActive = true;
  controlPoint = profile.controlPoint;
  connectionId = profile.connectionId;
  gattcIf = profile.gattcIf;
  portEXIT_CRITICAL(&phoneMux);

  uint8_t command[sizeof(appIdentifier) + 16] = {};
  size_t commandLength = 0;
  if (requestAppName)
  {
    command[commandLength++] = ANCS_COMMAND_GET_APP_ATTRIBUTES;
    size_t appIdentifierLength = strnlen(appIdentifier, sizeof(appIdentifier));
    memcpy(command + commandLength, appIdentifier, appIdentifierLength);
    commandLength += appIdentifierLength;
    command[commandLength++] = '\0';
    command[commandLength++] = ANCS_APP_ATTRIBUTE_DISPLAY_NAME;
  }
  else
  {
    command[commandLength++] = ANCS_COMMAND_GET_NOTIFICATION_ATTRIBUTES;
    command[commandLength++] = (uint8_t)(uid);
    command[commandLength++] = (uint8_t)(uid >> 8);
    command[commandLength++] = (uint8_t)(uid >> 16);
    command[commandLength++] = (uint8_t)(uid >> 24);
    command[commandLength++] = ANCS_ATTRIBUTE_APP_IDENTIFIER;
    command[commandLength++] = ANCS_ATTRIBUTE_TITLE;
    command[commandLength++] = 0x80;
    command[commandLength++] = 0x00;
    command[commandLength++] = ANCS_ATTRIBUTE_SUBTITLE;
    command[commandLength++] = 0x40;
    command[commandLength++] = 0x00;
    command[commandLength++] = ANCS_ATTRIBUTE_MESSAGE;
    command[commandLength++] = 0xC8;
    command[commandLength++] = 0x00;
  }
  esp_err_t result = esp_ble_gattc_write_char(
      gattcIf, connectionId, controlPoint, commandLength, command,
      ESP_GATT_WRITE_TYPE_RSP, ESP_GATT_AUTH_REQ_NONE);
  if (result != ESP_OK)
  {
    portENTER_CRITICAL(&phoneMux);
    attributeRequestActive = false;
    activeAppNameRequest = false;
    portEXIT_CRITICAL(&phoneMux);
    Serial.printf("Phone BLE: ANCS request failed (%d)\n", result);
  }
  return result == ESP_OK;
}

static void parseNotificationAttributes(const uint8_t *data, size_t length)
{
  if (length < 5 || data[0] != ANCS_COMMAND_GET_NOTIFICATION_ATTRIBUTES)
    return;

  uint32_t uid = (uint32_t)data[1] |
                 ((uint32_t)data[2] << 8) |
                 ((uint32_t)data[3] << 16) |
                 ((uint32_t)data[4] << 24);
  char title[sizeof(latestNotification.title)] = {};
  char subtitle[sizeof(latestNotification.subtitle)] = {};
  char message[sizeof(latestNotification.message)] = {};
  char appIdentifier[sizeof(pendingAppIdentifier)] = {};

  size_t offset = 5;
  while (offset + 3 <= length)
  {
    uint8_t attributeId = data[offset];
    uint16_t attributeLength = (uint16_t)data[offset + 1] |
                               ((uint16_t)data[offset + 2] << 8);
    offset += 3;
    if (attributeLength > length - offset)
      break;

    char *destination = nullptr;
    size_t capacity = 0;
    if (attributeId == ANCS_ATTRIBUTE_APP_IDENTIFIER)
    {
      size_t copyLength = min((size_t)attributeLength, sizeof(appIdentifier) - 1);
      memcpy(appIdentifier, data + offset, copyLength);
      appIdentifier[copyLength] = '\0';
    }
    else if (attributeId == ANCS_ATTRIBUTE_TITLE)
    {
      destination = title;
      capacity = sizeof(title);
    }
    else if (attributeId == ANCS_ATTRIBUTE_SUBTITLE)
    {
      destination = subtitle;
      capacity = sizeof(subtitle);
    }
    else if (attributeId == ANCS_ATTRIBUTE_MESSAGE)
    {
      destination = message;
      capacity = sizeof(message);
    }
    if (destination != nullptr)
    {
      size_t copyLength = min((size_t)attributeLength, capacity - 1);
      memcpy(destination, data + offset, copyLength);
      destination[copyLength] = '\0';
    }
    offset += attributeLength;
  }

  portENTER_CRITICAL(&phoneMux);
  bool isCurrent = attributeRequestActive && !activeAppNameRequest && activeUid == uid;
  if (isCurrent)
  {
    uint8_t category = activeCategory;
    if (title[0] == '\0')
    {
      const char *fallback = category == PHONE_CATEGORY_INCOMING_CALL ? "INCOMING CALL"
                 : category == PHONE_CATEGORY_MISSED_CALL ? "MISSED CALL"
                              : "IPHONE ALERT";
      strncpy(title, fallback, sizeof(title) - 1);
    }
    PhoneNotification notification{};
    notification.uid = uid;
    notification.category = category;
    notification.available = true;
    strncpy(notification.source, appIdentifier, sizeof(notification.source) - 1);
    strncpy(notification.title, title, sizeof(notification.title) - 1);
    strncpy(notification.subtitle, subtitle, sizeof(notification.subtitle) - 1);
    strncpy(notification.message, message, sizeof(notification.message) - 1);
    upsertHistoryEntry(notification);
    attributeRequestActive = false;
    activeAppNameRequest = false;
    if (appIdentifier[0] != '\0')
    {
      appNameRequestUid = uid;
      strncpy(pendingAppIdentifier, appIdentifier, sizeof(pendingAppIdentifier) - 1);
      appNameRequestPending = true;
    }
  }
  portEXIT_CRITICAL(&phoneMux);

  if (isCurrent)
    postPhoneNotification();
}

static void parseAppAttributes(const uint8_t *data, size_t length)
{
  if (length < 2 || data[0] != ANCS_COMMAND_GET_APP_ATTRIBUTES)
    return;

  size_t offset = 1;
  while (offset < length && data[offset] != '\0')
    offset++;
  if (offset >= length)
    return;
  offset++;

  char displayName[sizeof(latestNotification.source)] = {};
  while (offset + 3 <= length)
  {
    uint8_t attributeId = data[offset];
    uint16_t attributeLength = (uint16_t)data[offset + 1] |
                               ((uint16_t)data[offset + 2] << 8);
    offset += 3;
    if (attributeLength > length - offset)
      break;
    if (attributeId == ANCS_APP_ATTRIBUTE_DISPLAY_NAME)
    {
      size_t copyLength = min((size_t)attributeLength, sizeof(displayName) - 1);
      memcpy(displayName, data + offset, copyLength);
      displayName[copyLength] = '\0';
    }
    offset += attributeLength;
  }

  portENTER_CRITICAL(&phoneMux);
  bool isCurrent = attributeRequestActive && activeAppNameRequest;
  if (isCurrent)
  {
    int index = findHistoryIndex(activeUid);
    if (index >= 0 && displayName[0] != '\0')
      strncpy(notificationHistory[index].source, displayName,
              sizeof(notificationHistory[index].source) - 1);
    if (latestNotification.uid == activeUid && displayName[0] != '\0')
      strncpy(latestNotification.source, displayName, sizeof(latestNotification.source) - 1);
    attributeRequestActive = false;
    activeAppNameRequest = false;
  }
  portEXIT_CRITICAL(&phoneMux);

  if (isCurrent)
    postPhoneUpdate();
}

static void parseAncsResponse(const uint8_t *data, size_t length)
{
  if (length == 0)
    return;
  if (data[0] == ANCS_COMMAND_GET_NOTIFICATION_ATTRIBUTES)
    parseNotificationAttributes(data, length);
  else if (data[0] == ANCS_COMMAND_GET_APP_ATTRIBUTES)
    parseAppAttributes(data, length);
}

void processPhoneNotifications()
{
  uint8_t completedData[ANCS_BUFFER_SIZE];
  size_t completedLength = 0;
  portENTER_CRITICAL(&phoneMux);
  if (dataBufferLength > 0 && millis() - lastDataFragmentAt >= 150)
  {
    completedLength = dataBufferLength;
    memcpy(completedData, dataBuffer, completedLength);
    dataBufferLength = 0;
  }
  portEXIT_CRITICAL(&phoneMux);

  if (completedLength > 0)
    parseAncsResponse(completedData, completedLength);
  requestNextNotification();
}
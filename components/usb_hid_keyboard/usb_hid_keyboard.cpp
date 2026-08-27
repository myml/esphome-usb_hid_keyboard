#include "usb_hid_keyboard.h"

#include <stddef.h>

#include "class/hid/hid_device.h"
#include "esphome/core/log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "tinyusb.h"
#include "tinyusb_default_config.h"
#include "tusb.h"

namespace usb_hid::keyboard {

static const char *const TAG = "usb_hid_kbd";

static constexpr uint8_t HID_REPORT_ID_KEYBOARD = 1;
static constexpr uint8_t USB_HID_ITF_NUM = 0;
static constexpr uint8_t USB_HID_EP_IN = 0x81;
static constexpr uint8_t USB_HID_EP_SIZE = 16;
static constexpr uint8_t USB_HID_EP_INTERVAL_MS = 10;
static constexpr uint8_t STRING_DESC_INTERFACE = 4;

static bool g_usb_ready = false;
static bool g_tinyusb_installed = false;

const uint8_t g_hid_report_descriptor[] = {
    0x05, 0x01,        // Usage Page (Generic Desktop)
    0x09, 0x06,        // Usage (Keyboard)
    0xA1, 0x01,        // Collection (Application)
    0x85, HID_REPORT_ID_KEYBOARD,
    0x05, 0x07,        // Usage Page (Keyboard/Keypad)
    0x19, 0xE0,        // Usage Minimum (Keyboard LeftControl)
    0x29, 0xE7,        // Usage Maximum (Keyboard Right GUI)
    0x15, 0x00,        // Logical Minimum (0)
    0x25, 0x01,        // Logical Maximum (1)
    0x75, 0x01,        // Report Size (1)
    0x95, 0x08,        // Report Count (8)
    0x81, 0x02,        // Input (Data,Var,Abs)
    0x95, 0x01,        // Report Count (1)
    0x75, 0x08,        // Report Size (8)
    0x81, 0x03,        // Input (Const,Var,Abs)
    0x95, 0x06,        // Report Count (6)
    0x75, 0x08,        // Report Size (8)
    0x15, 0x00,        // Logical Minimum (0)
    0x25, 0x65,        // Logical Maximum (101)
    0x05, 0x07,        // Usage Page (Keyboard/Keypad)
    0x19, 0x00,        // Usage Minimum (Reserved)
    0x29, 0x65,        // Usage Maximum (Keyboard Application)
    0x81, 0x00,        // Input (Data,Array,Abs)
    0xC0               // End Collection
};

static const uint8_t g_hid_config_descriptor[] = {
    TUD_CONFIG_DESCRIPTOR(1, 1, 0, TUD_CONFIG_DESC_LEN + TUD_HID_DESC_LEN, 0, 100),
    TUD_HID_DESCRIPTOR(USB_HID_ITF_NUM, STRING_DESC_INTERFACE, false, sizeof(g_hid_report_descriptor), USB_HID_EP_IN,
                       USB_HID_EP_SIZE, USB_HID_EP_INTERVAL_MS),
};

static const char *g_hid_string_descriptor[] = {
    (char[]){0x09, 0x04},
    "AIBOX",
    "AIBOX Keyboard",
    "AIBOX0",
    "HID Keyboard",
};

static uint8_t ascii_to_hid_keycode(char c, bool &needs_shift) {
  needs_shift = false;

  switch (c) {
    case '!': needs_shift = true; return HID_KEY_1;
    case '@': needs_shift = true; return HID_KEY_2;
    case '#': needs_shift = true; return HID_KEY_3;
    case '$': needs_shift = true; return HID_KEY_4;
    case '%': needs_shift = true; return HID_KEY_5;
    case '^': needs_shift = true; return HID_KEY_6;
    case '&': needs_shift = true; return HID_KEY_7;
    case '*': needs_shift = true; return HID_KEY_8;
    case '1': return HID_KEY_1;
    case '2': return HID_KEY_2;
    case '3': return HID_KEY_3;
    case '4': return HID_KEY_4;
    case '5': return HID_KEY_5;
    case '6': return HID_KEY_6;
    case '7': return HID_KEY_7;
    case '8': return HID_KEY_8;
    case '9': return HID_KEY_9;
    case '0': return HID_KEY_0;
    case ' ': return HID_KEY_SPACE;
    case '-': return HID_KEY_MINUS;
    case '=': return HID_KEY_EQUAL;
    case ',': return HID_KEY_COMMA;
    case '.': return HID_KEY_PERIOD;
    case '/': return HID_KEY_SLASH;
    case '\n': return HID_KEY_ENTER;
    case '\t': return HID_KEY_TAB;
    default: break;
  }

  if (c >= 'a' && c <= 'z') {
    return static_cast<uint8_t>(HID_KEY_A + (c - 'a'));
  }
  if (c >= 'A' && c <= 'Z') {
    needs_shift = true;
    return static_cast<uint8_t>(HID_KEY_A + (c - 'A'));
  }

  return 0;
}

static bool send_keycode(uint8_t keycode, bool with_shift) {
  if (keycode == 0) {
    return false;
  }
  if (!g_usb_ready || !tud_mounted()) {
    ESP_LOGW(TAG, "USB not mounted yet; drop keycode=0x%02X", keycode);
    return false;
  }

  uint8_t keys[6] = {0};
  keys[0] = keycode;
  const uint8_t modifiers = with_shift ? KEYBOARD_MODIFIER_LEFTSHIFT : 0;

  tud_hid_keyboard_report(HID_REPORT_ID_KEYBOARD, modifiers, keys);
  vTaskDelay(pdMS_TO_TICKS(12));
  tud_hid_keyboard_report(HID_REPORT_ID_KEYBOARD, 0, nullptr);
  vTaskDelay(pdMS_TO_TICKS(12));
  return true;
}

void setup() {
  if (g_tinyusb_installed) {
    g_usb_ready = true;
    return;
  }

  tinyusb_config_t tusb_cfg = TINYUSB_DEFAULT_CONFIG();
  tusb_cfg.descriptor.device = nullptr;
  tusb_cfg.descriptor.full_speed_config = g_hid_config_descriptor;
  tusb_cfg.descriptor.string = g_hid_string_descriptor;
  tusb_cfg.descriptor.string_count = sizeof(g_hid_string_descriptor) / sizeof(g_hid_string_descriptor[0]);
#if (TUD_OPT_HIGH_SPEED)
  tusb_cfg.descriptor.high_speed_config = g_hid_config_descriptor;
#endif

  esp_err_t err = tinyusb_driver_install(&tusb_cfg);
  if (err != ESP_OK) {
    ESP_LOGE(TAG, "tinyusb_driver_install failed: %s", esp_err_to_name(err));
    g_usb_ready = false;
    g_tinyusb_installed = false;
    return;
  }

  g_tinyusb_installed = true;
  g_usb_ready = true;
  ESP_LOGI(TAG, "TinyUSB HID keyboard driver installed");
}

void type_text(const char *text) {
  if (text == nullptr || text[0] == '\0') {
    return;
  }
  if (!g_usb_ready) {
    ESP_LOGI(TAG, "USB HID first use, initializing stack");
    setup();
  }
  for (int i = 0; i < 100 && (!tud_mounted() || !tud_hid_ready()); i++) {
    vTaskDelay(pdMS_TO_TICKS(20));
  }
  if (!tud_mounted() || !tud_hid_ready()) {
    ESP_LOGW(TAG, "USB not mounted/ready; drop text");
    return;
  }

  for (size_t i = 0; text[i] != '\0'; i++) {
    bool needs_shift = false;
    uint8_t keycode = ascii_to_hid_keycode(text[i], needs_shift);
    if (keycode == 0) {
      ESP_LOGW(TAG, "Unsupported char for HID typing: 0x%02X", static_cast<unsigned>(text[i]));
      continue;
    }
    send_keycode(keycode, needs_shift);
  }
}

}  // namespace usb_hid::keyboard

extern "C" uint8_t const *tud_hid_descriptor_report_cb(uint8_t instance) {
  (void) instance;
  return usb_hid::keyboard::g_hid_report_descriptor;
}

extern "C" uint16_t tud_hid_get_report_cb(uint8_t instance, uint8_t report_id, hid_report_type_t report_type,
                                            uint8_t *buffer, uint16_t reqlen) {
  (void) instance;
  (void) report_id;
  (void) report_type;
  (void) buffer;
  (void) reqlen;
  return 0;
}

extern "C" void tud_hid_set_report_cb(uint8_t instance, uint8_t report_id, hid_report_type_t report_type,
                                        uint8_t const *buffer, uint16_t bufsize) {
  (void) instance;
  (void) report_id;
  (void) report_type;
  (void) buffer;
  (void) bufsize;
}

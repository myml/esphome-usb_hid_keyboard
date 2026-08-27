"""ESPHome external component: ESP32-S3 USB HID keyboard over TinyUSB.

Declares the ESP-IDF managed component ``espressif/esp_tinyusb`` and the
required TinyUSB sdkconfig options, and makes ``usb_hid_keyboard.h`` available
to the generated project (auto-included by ``esphome.h``) so YAML lambdas can
call ``usb_hid::keyboard::type_text()`` / ``setup()``.
"""

import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import esp32
from esphome.const import PLATFORM_ESP32

DEPENDENCIES = [PLATFORM_ESP32]

# ESP-IDF Component Registry managed component wrapping TinyUSB.
CONF_TINYUSB_VERSION = "tinyusb_version"
DEFAULT_TINYUSB_VERSION = "2.1.1"

CONFIG_SCHEMA = cv.Schema(
    {
        cv.Optional(CONF_TINYUSB_VERSION, default=DEFAULT_TINYUSB_VERSION): cv.string,
    }
)


async def to_code(config):
    # Same as:
    #   esp32:
    #     framework:
    #       components:
    #         - name: espressif/esp_tinyusb
    #           ref: <version>
    esp32.add_idf_component(
        name="espressif/esp_tinyusb", ref=config[CONF_TINYUSB_VERSION]
    )

    # Same as the previous `esp32.framework.sdkconfig_options:` entries.
    # NOTE: CONFIG_TINYUSB_HID_COUNT 是 int 类型 Kconfig 选项，必须传整数；
    # 传字符串 "1" 会被 ESPHome 写成 =\"1\"，Kconfig 解析失败回退为 0，
    # TinyUSB 的 HID 类就不会被编译进固件。
    esp32.add_idf_sdkconfig_option("CONFIG_TINYUSB_ENABLED", "y")
    esp32.add_idf_sdkconfig_option("CONFIG_TINYUSB_HID_COUNT", 1)
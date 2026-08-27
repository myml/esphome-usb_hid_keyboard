#pragma once

#include <stdint.h>

namespace usb_hid::keyboard {
void setup();
void type_text(const char *text);

}  // namespace usb_hid::keyboard

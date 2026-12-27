#pragma once
#include "Arduino.h"
struct Frames { struct { struct { operator uint32_t() const { return board.usb ? (uint32_t)board.ms : 0; } } sof_frame_index; } fram_num; };
extern Frames USB_SERIAL_JTAG;

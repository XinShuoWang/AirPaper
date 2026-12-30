#pragma once
#include "receiver.h"

namespace airpaper {
// Bind only after AWDL and AirDrop startup succeed. Earlier callbacks reject uploads.
void bind(Receiver &receiver);
unsigned failures();
const char *lastRejectedFormat();
}

extern "C" {
bool airpaper_available();
bool airpaper_open();
bool airpaper_feed(const uint8_t *data, size_t n);
bool airpaper_finish();
void airpaper_abort();
}

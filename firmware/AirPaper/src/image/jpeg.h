#pragma once
#include "../core/layout.h"
#include "../core/types.h"

namespace airpaper {
// One baseline JPEG. On success the reader has reached EOF and photo.rgb
// contains a white 432x576 RGB888 canvas with the oriented image at x,y.
// On failure discard the entire canvas and cancel the producer.
bool decode(Read read, void *context, Photo &photo);
} // namespace airpaper

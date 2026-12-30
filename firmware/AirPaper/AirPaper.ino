#if AIRPAPER_PANEL_CHECK
#if AIRPAPER_NO_PANEL
#error "Select either the panel check or headless build"
#endif
#include "src/app/panel_check.h"
#else
#include "src/app/application.h"
#endif

void setup() { airpaper::app::begin(); }
void loop() { airpaper::app::tick(); }

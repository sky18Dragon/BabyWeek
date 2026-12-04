#pragma once
#include "esp_err.h"
class Canvas;
// Owns hardware input, orientation and sleep for the single registered app.
esp_err_t sticky_app_start(Canvas &canvas);

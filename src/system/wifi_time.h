#pragma once
#include "time_sync_view.h"
#include <cstdint>

// All entry points run on the pregnancy task. Only the HTTP server receives
// forms on another task. Its queue is drained before switching to STA.
namespace wifi_time {
void load();
const TimeSyncView &view();
bool busy();
bool configured();
void provision();
void cancel();
void forget();
void sync(uint32_t local_now);
void automatic(uint32_t local_now, bool invalid_clock);
enum class Change { None, State, Sample };
Change poll(uint32_t local_now, uint32_t &sample);
void complete(bool clock_written, uint32_t sample);
} // namespace wifi_time

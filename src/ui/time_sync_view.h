#pragma once
#include <cstdint>

enum class SyncStatus : uint8_t {
  NotConfigured, Ready, Portal, Connecting, Synchronizing, Synced,
  Offline, TimeUnavailable, ClockError, StorageError, Expired, StartError
};
struct TimeSyncView {
  SyncStatus status = SyncStatus::NotConfigured;
  char hotspot[20]{};
  char access_key[13]{};
  uint32_t last_success = 0; // local epoch seconds
  int offset_minutes = 480;
};

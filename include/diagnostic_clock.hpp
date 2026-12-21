#pragma once
#include <cstdint>
namespace ase {
// Host observation/acceptance times, not physical sensor timestamps.
// Last timestamp persists across reporting windows; only maxima/counts reset.
struct EventClock {
  uint64_t last=0, maxGap=0;
  uint32_t count=0;
  bool seen=false;
  bool mark(uint64_t t) {
    if(seen && t<=last) return false;
    if(seen && t-last>maxGap) maxGap=t-last;
    seen=true; last=t; ++count; return true;
  }
  int64_t age(uint64_t now) const {
    return seen && now>=last ? int64_t(now-last) : -1;
  }
  void clearWindow(){count=0;maxGap=0;}
};
// Cooperative, phase-locked publication; skip overdue slots rather than burst.
// Each successful poll produces at most one publication, at actual time now.
struct PublishClock {
  static constexpr uint64_t period=10000; // initial 100 Hz policy target
  uint64_t next=0, maxLate=0, skipped=0;
  EventClock events;
  void start(uint64_t now){*this=PublishClock{};next=now+period;}
  bool due(uint64_t now) {
    if(now<next) return false;
    const uint64_t d=now-next, missed=d/period, late=d%period;
    next=now-late+period; skipped+=missed;
    if(late>maxLate)maxLate=late;
    return events.mark(now);
  }
  void clearWindow(){events.clearWindow();maxLate=skipped=0;}
};
}

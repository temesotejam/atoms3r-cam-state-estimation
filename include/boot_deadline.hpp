#pragma once
#include <cstdint>
namespace ase {
// Owner-only predicate. Caller retains the consumed sequence when releasing.
inline bool bootExpired(uint64_t start,uint64_t end,uint64_t ready,
                        uint64_t now,bool pending) {
  return now<start || now>end || now-start>3000000 ||
    (pending && (now<ready || now-ready>20000));
}
// Inclusive deadline; subtraction avoids overflow near UINT64_MAX.
inline bool bootDeadline(uint64_t start,uint64_t end,uint64_t ready,
                         uint64_t now,uint64_t tail) {
  return !bootExpired(start,end,ready,now,true) &&
    tail<=end-now && tail<=3000000-(now-start) &&
    tail<=20000-(now-ready);
}
}

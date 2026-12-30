// Isolated code-generation comparison; no estimator or hardware execution.
#include "pose_window_retire.hpp"
#include "pose_window_stop_load.hpp"
using ase::PoseSlot;
using Old40 = ase::PoseWindowRetire<40,50>;
using Old100 = ase::PoseWindowRetire<100,50>;
using New40 = ase::PoseWindowStopLoad<40,50>;
using New100 = ase::PoseWindowStopLoad<100,50>;
#define ASE_EXPORT extern "C" __attribute__((noinline,noclone,used))
#define ASE_PROBE(P,T) \
    ASE_EXPORT bool P##_begin(T* p, uint32_t slot) { return p->begin(slot); } \
    ASE_EXPORT bool P##_complete(T* p, PoseSlot s) { return p->complete(s); } \
    ASE_EXPORT void P##_stop(T* p) { p->requestStop(); } \
    ASE_EXPORT bool P##_retire(T* p, uint32_t horizon) { return p->retire(horizon); } \
    ASE_EXPORT bool P##_ack(const T* p) { return p->acknowledged(); } \
    ASE_EXPORT uint32_t P##_size() { return sizeof(T); }
ASE_PROBE(ase_old40,Old40)
ASE_PROBE(ase_old100,Old100)
ASE_PROBE(ase_new40,New40)
ASE_PROBE(ase_new100,New100)

#ifdef ASE_CODEGEN_HOST_SMOKE
#include <cstdio>
template<class T, uint32_t N>
bool exercise(bool (*begin)(T*,uint32_t), bool (*complete)(T*,PoseSlot),
              void (*stop)(T*), bool (*retire)(T*,uint32_t), bool (*ack)(const T*)) {
    T p;
    for (uint32_t w=0; w<50; ++w) {
        for (uint32_t i=1; i<N; ++i) {
            if (!begin(&p,w*N+i)) return false;
            if (w==49 && i==N-1) {
                stop(&p);
                if (retire(&p,50) || ack(&p)) return false;
            }
            if (!complete(&p,i==1?PoseSlot::Late:PoseSlot::Fresh)) return false;
        }
    }
    uint32_t closed=0,missing=0,late=0;
    return retire(&p,50) && ack(&p) && !begin(&p,0) &&
           p.totals(closed,missing,late) && closed==50 && missing==50 && late==50;
}
#define ASE_RUN(P,T,N) exercise<T,N>(P##_begin,P##_complete,P##_stop,P##_retire,P##_ack)
int main() {
    const bool ok=ASE_RUN(ase_old40,Old40,40) && ASE_RUN(ase_old100,Old100,100) &&
                  ASE_RUN(ase_new40,New40,40) && ASE_RUN(ase_new100,New100,100);
    std::printf("pose-stop-codegen host=%d old=%u/%u new=%u/%u\n",int(ok),
                ase_old40_size(),ase_old100_size(),ase_new40_size(),ase_new100_size());
    return ok?0:1;
}
#endif

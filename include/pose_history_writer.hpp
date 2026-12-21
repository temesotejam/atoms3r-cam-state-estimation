#pragma once
#include "async_imu.hpp"
#include "continuous_pose_history.hpp"
namespace ase {
// Single estimator-owner task only. Call once after gyro AND accel events for
// a poll, even if accel() returned false (prediction may have advanced).
// Consumers may access only the synchronized history, not the writer state.
template<std::size_t N,class Lock> class PoseHistoryWriter {
public:
    using History=ContinuousPoseHistory<N,Lock>;
    enum class Result { unchanged, stored, rejected, invalidated };
    History& history(){return history_;}
    // Call on every estimator reset/mode change. The common clock remains monotonic.
    void invalidate(){history_.invalidate();have_=false;}
    Result sample(const AsyncTilt& f,uint64_t now){
        AsyncPoseState s{};
        if(!f.snapshot(now,s)){
            if(!have_)return Result::unchanged;
            invalidate();return Result::invalidated;
        }
        if(have_&&s.stateUs==last_.stateUs){
            const auto a=s.q,b=last_.q;
            if(s.gyroUs==last_.gyroUs&&a.w==b.w&&a.x==b.x&&a.y==b.y&&a.z==b.z)
                return Result::unchanged;
            // A second event at the same state time changed an already published
            // sample. Do not replace it in place or retain that epoch.
            history_.invalidate();last_=s;return Result::invalidated;
        }
        last_=s;have_=true;
        const auto r=history_.push(s.stateUs,s.gyroUs,s.q);
        if(r==History::Push::bad_time)history_.invalidate();
        return r==History::Push::stored?Result::stored:Result::rejected;
    }
private:
    History history_{};
    AsyncPoseState last_{};
    bool have_=false;
};
}

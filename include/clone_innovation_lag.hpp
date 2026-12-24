#pragma once
#include <cmath>
#include <cstdint>

namespace clone_lag {
// Single owner; timestamps identify unique frames within epoch. Basis ID must
// encode physical axis, calibration, observation mode and normalization policy.
class Lag {
 public:
  enum class Status { invalid, wrong_block, stale, seed, pair, full };
  void reset(uint32_t epoch, uint32_t basis, uint32_t period_us,
             uint32_t tolerance_us) {
    *this = Lag();
    epoch_=epoch; basis_=basis; period_=period_us; tol_=tolerance_us;
    ready_=period_>0 && tol_<period_;
  }
  void breakChain() { prev_valid_=false; }
  uint32_t count() const { return n_; }
  Status push(uint32_t epoch, uint32_t basis, uint64_t ref, uint64_t obs, float z) {
    if (n_==4096) return Status::full;
    if (!ready_ || epoch!=epoch_ || basis!=basis_) {
      breakChain(); return Status::wrong_block;
    }
    if (obs<=last_obs_) { breakChain(); return Status::stale; }
    // Advance the watermark even for a missing/invalid observation.
    const uint64_t old=last_obs_;
    last_obs_=obs;
    if (obs<=ref || !std::isfinite(z) || std::fabs(z)>32.0f) {
      breakChain(); return Status::invalid;
    }
    const uint64_t dt=obs-ref;
    if (dt<uint64_t(period_)-tol_ || dt>uint64_t(period_)+tol_) {
      breakChain(); return Status::invalid;
    }
    const bool join=prev_valid_ && old==ref;
    const float x=prev_; prev_=z; prev_valid_=true;
    if (!join) return Status::seed;
    const float inv=1.0f/float(++n_);
    const float dx=x-mx_,dy=z-my_;
    mx_+=dx*inv; my_+=dy*inv;
    xx_+=dx*(x-mx_); yy_+=dy*(z-my_); xy_+=dx*(z-my_);
    return Status::pair;
  }
  // Descriptive Pearson correlation, not an R estimate or independence test.
  bool rho(float& out) const {
    // Reject near-constant normalized residuals (provisional variance floor).
    if (n_<2 || xx_<=float(n_)*1e-6f || yy_<=float(n_)*1e-6f) return false;
    const float r=xy_/std::sqrt(xx_*yy_);
    if (!std::isfinite(r) || std::fabs(r)>1.0001f) return false;
    out=r>1.0f?1.0f:(r< -1.0f?-1.0f:r);
    return true;
  }
 private:
  uint64_t last_obs_=0;
  uint32_t epoch_=0,basis_=0,period_=0,tol_=0,n_=0;
  float mx_=0,my_=0,xx_=0,yy_=0,xy_=0,prev_=0;
  bool ready_=false,prev_valid_=false;
};
} // namespace clone_lag

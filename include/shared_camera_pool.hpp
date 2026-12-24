#pragma once
#include <cstdint>
#include <cstddef>
#include <limits>
namespace ase {
// Metadata only. All calls require the same external lock. One writer,
// one lease per client. Payload access outside lock only with live tickets.
// Stop new calls and drain before destroying pool or payload.
template <std::size_t S, std::size_t C> class CameraPool {
    static_assert(S>0 && S<255 && C>0 && C<255,"bounded indices");
public:
    static constexpr uint8_t none=255;
    struct Ticket {
        const CameraPool* owner=nullptr;
        uint64_t id=0;
        uint8_t slot=none, client=none;
        explicit operator bool() const { return id!=0; }
    };
    struct Frame { uint64_t sequence=0, driver_us=0, received_us=0; };
    CameraPool()=default;
    CameraPool(const CameraPool&)=delete;
    CameraPool& operator=(const CameraPool&)=delete;
    Ticket reserve() {
        if(writer_.id) return {};
        for(std::size_t i=0;i<S;++i) {
            if(i==latest_) continue;
            bool held=false;
            for(const auto& t:readers_) if(t.id && t.slot==i) held=true;
            if(!held) {
                writer_=make(uint8_t(i),none);
                // A reservation permits payload writes before publish/cancel.
                // Old metadata must no longer authorize any exact read.
                if(writer_) frames_[i]=Frame{};
                return writer_;
            }
        }
        return {};
    }
    bool publish(const Ticket& t,uint64_t driver_us,uint64_t received_us) {
        if(!matches(t,writer_)) return false;
        Frame& f=frames_[t.slot];
        f.sequence=t.id; f.driver_us=driver_us; f.received_us=received_us;
        latest_=t.slot; writer_=Ticket{}; return true;
    }
    bool cancel(const Ticket& t) {
        if(!matches(t,writer_)) return false;
        writer_=Ticket{}; return true;
    }
    Ticket acquire(std::size_t client,Frame& frame) {
        if(client>=C || latest_==none || readers_[client].id) return {};
        Ticket t=make(latest_,uint8_t(client));
        if(t.id) {readers_[client]=t; frame=frames_[latest_];}
        return t;
    }
    // Best effort: only a still-published, not reserved slot can be leased.
    // Sequence is the publication ID, NOT the reader's lease ID.
    // Failure leaves frame unchanged; never substitutes a newer image.
    Ticket acquireExact(std::size_t client,uint64_t seq,uint64_t driverUs,Frame& frame) {
        if(client>=C || !seq || readers_[client].id) return {};
        for(std::size_t i=0;i<S;++i) {
            if((writer_.id && writer_.slot==i) || frames_[i].sequence!=seq ||
               frames_[i].driver_us!=driverUs) continue;
            Ticket t=make(uint8_t(i),uint8_t(client));
            if(t.id) {readers_[client]=t; frame=frames_[i];}
            return t;
        }
        return {};
    }
    bool release(const Ticket& t) {
        if(t.client>=C || !matches(t,readers_[t.client])) return false;
        readers_[t.client]=Ticket{}; return true;
    }
    bool drained() const {
        if(writer_.id) return false;
        for(const auto& t:readers_) if(t.id) return false;
        return true;
    }
private:
    Ticket make(uint8_t slot,uint8_t client) {
        if(serial_==std::numeric_limits<uint64_t>::max()) return {};
        Ticket t; t.owner=this; t.id=++serial_; t.slot=slot; t.client=client; return t;
    }
    bool matches(const Ticket& a,const Ticket& b) const {
        return a.owner==this && a.id && a.id==b.id && a.slot==b.slot && a.client==b.client;
    }
    Frame frames_[S]{};
    Ticket readers_[C]{},writer_{};
    uint64_t serial_=0;
    uint8_t latest_=none;
};
} // namespace ase

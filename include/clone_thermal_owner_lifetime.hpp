#pragma once
#include <cstdint>
#include <limits>
#include <type_traits>
namespace ase {
template<class Counter> class OwnerLifetimeCounter;
template<class T> class OwnerLifetimeEnvelope;
// Same boot, one supervisor, external serialization. A handle is bound when
// producer/worker is created, NOT looked up afresh when its result arrives.
// Identity is not a lock, a retirement proof, or a security credential.
class OwnerLifetimeHandle {
    uint64_t id_=0;
    explicit constexpr OwnerLifetimeHandle(uint64_t id):id_(id){}
    template<class> friend class OwnerLifetimeCounter;
    template<class> friend class OwnerLifetimeEnvelope;
public:
    constexpr OwnerLifetimeHandle()=default;
    constexpr bool valid() const {return id_!=0;}
    template<class T> OwnerLifetimeEnvelope<T> stamp(const T& payload) const;
};
// One counter must outlive EVERY owner and stale channel in its boot domain.
// No reset/copy/move. Narrow Counter is for exhaustive host exhaustion tests.
template<class Counter=uint64_t> class OwnerLifetimeCounter {
    static_assert(std::is_integral<Counter>::value&&std::is_unsigned<Counter>::value&&
        !std::is_same<Counter,bool>::value&&sizeof(Counter)<=sizeof(uint64_t),"unsigned counter");
    Counter last_=0;
public:
    OwnerLifetimeCounter()=default;
    OwnerLifetimeCounter(const OwnerLifetimeCounter&)=delete;
    OwnerLifetimeCounter& operator=(const OwnerLifetimeCounter&)=delete;
    OwnerLifetimeHandle issue(){
        if(last_==std::numeric_limits<Counter>::max())return {};
        ++last_;return OwnerLifetimeHandle(static_cast<uint64_t>(last_));
    }
};
// Private tag/payload; no in-place retag API. Whole-envelope copies are OK.
// Source code with a current handle can still mislabel old raw payloads.
// Do not deserialize arbitrary bytes as a trusted envelope.
template<class T> class OwnerLifetimeEnvelope {
    static_assert(std::is_trivially_copyable<T>::value&&
        std::is_trivially_copy_assignable<T>::value&&std::is_default_constructible<T>::value,"queue payload");
    uint64_t id_=0;
    T value_{};
    OwnerLifetimeEnvelope(uint64_t id,const T& value):id_(id),value_(value){}
    friend class OwnerLifetimeHandle;
public:
    OwnerLifetimeEnvelope()=default;
    bool matches(OwnerLifetimeHandle expected) const {return id_!=0&&id_==expected.id_;}
    bool copyFor(OwnerLifetimeHandle expected,T& out) const {
        if(!matches(expected))return false;
        out=value_;return true;
    }
    // Call only under existing owner serialization. No reference may escape.
    // False means identity rejection only; callback owns local seq/age checks.
    template<class Visit> bool dispatch(OwnerLifetimeHandle expected,Visit&& visit) const {
        if(!matches(expected))return false;
        visit(value_);return true;
    }
};
template<class T> OwnerLifetimeEnvelope<T> OwnerLifetimeHandle::stamp(const T& payload) const {
    if(!valid())return {};
    return OwnerLifetimeEnvelope<T>(id_,payload);
}
} // namespace ase

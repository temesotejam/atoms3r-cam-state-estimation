#pragma once
#include <cstdarg>
#include <cstdio>
#include <cstdint>
#include <cstring>
namespace ase {
struct LogRecord {
    static constexpr size_t capacity=768;
    char bytes[capacity];
    uint16_t len;
};
// No partial record is enqueued on format failure/truncation.
inline bool logRecordV(LogRecord& out,const char* fmt,va_list args){
    out.len=0;
    const int n=std::vsnprintf(out.bytes,sizeof(out.bytes),fmt,args);
    if(n<=0 || size_t(n)>=sizeof(out.bytes) || out.bytes[n-1]!='\n')return false;
    out.len=static_cast<uint16_t>(n);return true;
}
inline bool logRecord(LogRecord& out,const char* fmt,...){
    va_list args;va_start(args,fmt);
    const bool ok=logRecordV(out,fmt,args);va_end(args);return ok;
}
}

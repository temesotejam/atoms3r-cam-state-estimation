#include "diagnostic_log_record.hpp"
#include <cassert>
#include <cstdio>
#include <string>
int main(){
    ase::LogRecord r{};
    assert(ase::logRecord(r,"imu=%d q=%f\n",42,1.0));
    assert(std::string(r.bytes,r.len)=="imu=42 q=1.000000\n");
    assert(!ase::logRecord(r,"no newline")&&r.len==0);
    assert(!ase::logRecord(r,"%s","")&&r.len==0);
    std::string edge(766,'a');
    assert(ase::logRecord(r,"%s\n",edge.c_str())&&r.len==767);
    edge.push_back('b');
    assert(!ase::logRecord(r,"%s\n",edge.c_str())&&r.len==0);
    std::printf("diagnostic_log_record PASS size=%zu payload=%zu\n",sizeof(r),ase::LogRecord::capacity);
}

#include "pose_camera_slots.hpp"
#include <cassert>
#include <cstdio>
#include <initializer_list>
int main(){
    using ase::PoseCameraSlots;
    unsigned checks=0;
    for(unsigned phase=0;phase<100000;phase+=1000){
        for(unsigned step: {1000u,17000u,100000u,130000u,250000u}){
            PoseCameraSlots s;uint32_t k=99;
            constexpr uint64_t first=123456;
            assert(!s.claim(first,first-1,k)&&k==99);
            bool seen[50]={};unsigned expected=0;
            for(uint64_t t=phase;t<5000000;t+=step){
                unsigned j=t/100000;bool want=!seen[j];
                assert(s.claim(first,first+t,k)==want);
                if(want){seen[j]=true;++expected;assert(k==j);}
                assert(!s.claim(first,first+t,k));
                ++checks;
            }
            assert(s.claimed==expected&&s.missed()+expected==50);
            assert(!s.claim(first,first+5000000,k));
            for(unsigned j=0;j<50;++j){
                assert(PoseCameraSlots::onTime(first,j,first+j*100000));
                assert(PoseCameraSlots::onTime(first,j,first+(j+1)*100000-1));
                assert(!PoseCameraSlots::onTime(first,j,first+(j+1)*100000));
            }
        }
    }
    std::printf("checks=%u sizeof=%zu\n",checks,sizeof(PoseCameraSlots));
}

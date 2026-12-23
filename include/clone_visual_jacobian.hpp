#pragma once
#include <cmath>
#include <cstdint>
namespace ase {
// D: reference camera -> observed camera; C: IMU -> camera.
// Both row-major SO(3), copied from the exact tracking linearization.
struct CloneVisualLinearization { float d[3][3], c[3][3]; };
struct CloneVisualRows { float h[3][6], z[3]; unsigned rank; };
inline bool cloneVisualRotationValid(const float (&m)[3][3]) {
    for(unsigned i=0;i<3;++i)for(unsigned j=0;j<3;++j){
        if(!std::isfinite(m[i][j])||std::fabs(m[i][j])>1.001f)return false;
        float s=0;for(unsigned k=0;k<3;++k)s+=m[i][k]*m[j][k];
        if(std::fabs(s-(i==j?1.f:0.f))>1e-3f)return false;
    }
    const float det=m[0][0]*(m[1][1]*m[2][2]-m[1][2]*m[2][1])
        -m[0][1]*(m[1][0]*m[2][2]-m[1][2]*m[2][0])
        +m[0][2]*(m[1][0]*m[2][1]-m[1][1]*m[2][0]);
    return std::fabs(det-1.f)<=1e-3f;
}
// QR row = [B_x,B_y,B_z,rhs]. H order = [reference, observed].
// Caller must match epoch, revisions and both clone timestamps; no rebasing.
// No output mutation on failure. Does not gate or calibrate the residual.
inline bool cloneVisualRows(const CloneVisualLinearization& l,
                            const float (&row)[3][4],unsigned rank,CloneVisualRows& out){
    if(rank<1||rank>3||!cloneVisualRotationValid(l.d)||!cloneVisualRotationValid(l.c))return false;
    float dc[3][3]={};
    for(unsigned i=0;i<3;++i)for(unsigned j=0;j<3;++j)
        for(unsigned k=0;k<3;++k)dc[i][j]+=l.d[i][k]*l.c[k][j];
    CloneVisualRows v{};v.rank=rank;
    for(unsigned i=0;i<rank;++i){
        for(float x:row[i])if(!std::isfinite(x)||std::fabs(x)>1e7f)return false;
        v.z[i]=row[i][3];
        for(unsigned j=0;j<3;++j)for(unsigned k=0;k<3;++k){
            v.h[i][j]+=row[i][k]*dc[k][j];
            v.h[i][j+3]-=row[i][k]*l.c[k][j];
        }
    }
    out=v;return true;
}
} // namespace ase

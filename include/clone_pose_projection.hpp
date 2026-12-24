#pragma once
#include "rotation_prediction.hpp"
#include "clone_visual_jacobian.hpp"
namespace ase {
// Inputs: IMU->world poses at the exact reference and observation times;
// ci: IMU->camera. Caller owns timestamp, calibration revision and gyro coverage.
// No independent history interpolation on the image worker.
inline void cloneUnitQuatMatrix(Quat q,float (&r)[3][3]){
    const float w=q.w,x=q.x,y=q.y,z=q.z;
    r[0][0]=1-2*(y*y+z*z);r[0][1]=2*(x*y-w*z);r[0][2]=2*(x*z+w*y);
    r[1][0]=2*(x*y+w*z);r[1][1]=1-2*(x*x+z*z);r[1][2]=2*(y*z-w*x);
    r[2][0]=2*(x*z-w*y);r[2][1]=2*(y*z+w*x);r[2][2]=1-2*(x*x+y*y);
}
inline bool cloneBuildPoseLinearization(Quat ref,Quat obs,Quat ci,CloneVisualLinearization& out){
    if(!normalize(ref)||!normalize(obs)||!normalize(ci))return false;
    Quat d=rotMul(rotMul(rotMul(ci,rotConj(obs)),ref),rotConj(ci));
    if(!normalize(d))return false;
    CloneVisualLinearization next{};
    cloneUnitQuatMatrix(ci,next.c);cloneUnitQuatMatrix(d,next.d);
    if(!cloneVisualRotationValid(next.c)||!cloneVisualRotationValid(next.d))return false;
    out=next;return true;
}
// Worker uses the exact frozen D from the ticket, rather than recomputing D
// from a separate IMU history. Same pinhole homography as RotationPrediction.
// Intrinsics must belong to the ticket's calibration ID. No distortion model.
// Invalid input clears valid (the prior homography must not be used).
inline bool cloneBuildSnapshotPrediction(const CloneVisualLinearization& l,
        float fx,float fy,float cx,float cy,RotationPrediction& out){
    out.valid=false;
    if(!(fx>0&&fy>0&&std::isfinite(fx)&&std::isfinite(fy)&&
         std::isfinite(cx)&&std::isfinite(cy))||
       !cloneVisualRotationValid(l.d)||!cloneVisualRotationValid(l.c))return false;
    float a[3][3];
    for(unsigned i=0;i<3;++i){
        a[i][0]=l.d[i][0]/fx;a[i][1]=l.d[i][1]/fy;
        a[i][2]=l.d[i][2]-a[i][0]*cx-a[i][1]*cy;
    }
    for(unsigned j=0;j<3;++j){
        out.h[j]=fx*a[0][j]+cx*a[2][j];
        out.h[3+j]=fy*a[1][j]+cy*a[2][j];out.h[6+j]=a[2][j];
    }
    for(float x:out.h)if(!std::isfinite(x))return false;
    out.valid=true;return true;
}
} // namespace ase

#pragma once
#include <cstddef>
#include <cstdint>
namespace ase {
constexpr std::size_t cameraWidth=160, cameraHeight=120;
constexpr std::size_t cameraBytes(bool yuv) {
    return cameraWidth*cameraHeight*(yuv?2u:1u);
}
// The diagnostic accepts only tightly packed expected-size frames.
// Unknown strides or formats must not silently become valid observations.
inline bool cameraFrameOK(const void* data, std::size_t w, std::size_t h,
                          std::size_t bytes, bool expectedFormat, bool yuv) {
    return data && expectedFormat && w==cameraWidth && h==cameraHeight &&
           bytes==cameraBytes(yuv);
}
}

#pragma once
#include "Params.h"
namespace bleood {

// Pitch classes relative to the root that a scale allows.
inline bool scaleAllows(Scale s, int relPc) {
    static const bool tbl[(int)Scale::NumScales][12] = {
        {1,1,1,1,1,1,1,1,1,1,1,1}, // chromatic
        {1,0,1,0,1,1,0,1,0,1,0,1}, // major
        {1,0,1,1,0,1,0,1,1,0,1,0}, // natural minor
        {1,0,1,1,0,1,0,1,1,0,0,1}, // harmonic minor
        {1,0,0,1,0,1,0,1,0,0,1,0}, // minor pentatonic
        {1,0,1,0,1,0,0,1,0,1,0,0}, // major pentatonic
    };
    return tbl[(int)s][((relPc % 12) + 12) % 12];
}

} // namespace bleood

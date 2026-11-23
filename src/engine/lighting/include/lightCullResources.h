#pragma once

#include "bufferTypes.h"
#include "bindlessTypes.h"

typedef struct LightCullResources
{
    SSBOBufferManager lightIndexList;    // per-frame ring
    SSBOBufferManager lightGrid;         // per-frame ring
    SSBOBufferManager globalIndexCount;  // per-frame ring (one uint32 each)

    BindlessHandle*   lightIndexListHandles;   // [maxFrames]
    BindlessHandle*   lightGridHandles;        // [maxFrames]
    BindlessHandle*   globalIndexCountHandles; // [maxFrames]
} LightCullResources;

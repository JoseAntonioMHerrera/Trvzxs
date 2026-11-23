#pragma once

#include "deviceManagmentTypes.h"
#include "geometryPipelineTypes.h"
#include "swapchainManager.h"

#ifdef __cplusplus
extern "C" {
#endif

void rebuildClusterAABBsOnResize(LogicalDevice *ld,
                                 GraphicPipelineToSurface *lightPipeline,
                                 GraphicSwapchain *dsm);

#ifdef __cplusplus
}
#endif

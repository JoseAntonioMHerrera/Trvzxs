#pragma once

#include "initContext.hpp"

extern "C"
{
#include "passData.h"
#include "renderGraph.h"
}

void metaInitRenderGraph(MetaInitContext   &ctx,
                         RenderGraph       *renderGraph,
                         DepthPrepassData  *depthPrepassData,
                         ModelPassData     *modelPassData,
                         LightPassData     *lightPassData,
                         ParticlePassData  *particlePassData,
                         ComputePassData   *computePassData);

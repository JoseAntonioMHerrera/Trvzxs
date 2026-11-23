#pragma once

#include "initContext.hpp"

extern "C"
{
#include "renderGraph.h"
}

void metaInitPipelines(MetaInitContext &ctx, RenderGraph *renderGraph);

#include "metaEngine.hpp"

#include "initContext.hpp"
#include "initBindless.hpp"
#include "initBindlessRegistration.hpp"
#include "initDeviceFeatures.hpp"
#include "initDisplay.hpp"
#include "initGeometryBuffers.hpp"
#include "initInstance.hpp"
#include "initPipelines.hpp"
#include "initRenderGraph.hpp"
#include "initStorageBuffers.hpp"
#include "initSwapchainResources.hpp"
#include "initTextures.hpp"
#include "initUniformBuffers.hpp"

#include <cassert>
#include <cstdlib>

extern "C"
{
#include "main_vulkan.h"
#include "clusterGPU.h"
#include "deletionQueue.h"
}

void MetaEngine::initVkInstance(SDL_Window *window)
{
    (void)window;
    DeviceManager *dm = (DeviceManager *)malloc(sizeof(DeviceManager));
    this->deviceManager =
        MetaObject<DeviceManager, void (*)(DeviceManager *)>(
            dm, freeDeviceManager);
}

void MetaEngine::bulkInitVulkanWithScene(SDL_Window *window, Scene *scene)
{
    MetaInitContext _initCtx{};
    _initCtx.dm = this->deviceManager.getStruct();
    metaInitInstance(_initCtx, window);
    metaInitDeviceFeatures(_initCtx);

    metaInitDisplay(_initCtx, scene, window);
    this->scene.setScene(scene->getScene());

    metaInitSwapchainResources(_initCtx, window);
    metaInitBindless(_initCtx);

    metaInitTextures(_initCtx);
    metaInitUniformBuffers(_initCtx);
    metaInitStorageBuffers(_initCtx);
    metaInitGeometryBuffers(_initCtx);
    metaInitBindlessRegistration(_initCtx);

    metaInitRenderGraph(_initCtx,
                        &this->renderGraph,
                        &this->depthPrepassData,
                        &this->modelPassData,
                        &this->lightPassData,
                        &this->particlePassData,
                        &this->computePassData);
    metaInitPipelines(_initCtx, &this->renderGraph);

    this->displayManager =
        MetaObject<DisplayManager, void (*)(DisplayManager *)>(
            _initCtx.dispM, freeDisplayManager);
    this->scene.addCamera3D(scene->getCamera3D());

    assert(deletionQueueIsEmpty(&_initCtx.ld->deletionQueue));
}

void MetaEngine::metaCleanup()
{
    DeviceManager            *dm    = this->deviceManager.getStruct();
    LogicalDevice            *ld    = dm->lDevice[dm->deviceIndex];
    DisplayManager           *dispM = ld->displayManager;
    GraphicPipelineToSurface *gdp   = &dispM->graphicPipeline[0];

    // Render graph first: it needs the VMA allocator alive (destroyed inside
    // cleanup). It also owns every pipeline's render pass.
    vkDeviceWaitIdle(ld->device);
    rgDestroy(&this->renderGraph);

    cleanup(dm, ld, dispM, gdp, dm->logCallback);
}

void MetaEngine::metaDrawFrame(SDL_Window *window, float deltaTime)
{
    DeviceManager *dm = this->deviceManager.getStruct();
    Camera3D camera = *this->scene.getCamera3D();
    LogicalDevice *ld = dm->lDevice[dm->deviceIndex];

    drawFrame(
        &dm->pDevice[dm->gpuIndex],
        ld,
        ld->displayManager,
        &ld->displayManager->graphicPipeline[0],
        &ld->displayManager->graphicPipeline[1],
        &ld->displayManager->graphicPipeline[2],
        ld->device, window, deltaTime, camera,
        &this->renderGraph);
}

void MetaEngine::metaRecreateSwapchain(SDL_Window *window)
{
    DeviceManager *dm = this->deviceManager.getStruct();
    LogicalDevice *ld = dm->lDevice[dm->deviceIndex];
    recreateSwapChain(
        &dm->pDevice[dm->gpuIndex],
        ld,
        window,
        &this->renderGraph);
    rebuildClusterAABBsOnResize(
        ld,
        &ld->displayManager->graphicPipeline[2],
        ld->displayManager->graphicPipeline[0].swapchain);
}

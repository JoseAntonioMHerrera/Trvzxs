#include <SDL_stdinc.h>
#include <SDL_vulkan.h>
#include <stdint.h>
#include <time.h>
#include <vulkan/vulkan.h>
#include <assert.h>
#include "string_helper_macros.h"
#include "comparation_helper_macros.h"
#include <vulkan/vulkan_core.h>
#include "file_functions.h"
#include "vertex.h"
#include <vulkan/vulkan_core.h>
#include "strictDebug.h"
#include "main_vulkan.h"
#include "deviceManagment.h"
#include "cglm.h"
#include "graphicsPipeline.h"
#include "commandPool.h"
#include "displayManager.h"
#include "swapchainManager.h"
#include "uniformBuffer.h"
#include "bindless.h"
#include "perPassLayouts.h"
#include "textureManager.h"
#include "primitives.h"
#include "scene.h"
#include "deletionQueue.h"
#include "lightCullResources.h"

void destroyDebugCallbackForVulkan(VkInstance *instance, VkDebugUtilsMessengerEXT *callback_messenger)
{
    PFN_vkDestroyDebugUtilsMessengerEXT vkDestroyDebugUtilsMessengerEXT = VK_NULL_HANDLE;
    vkDestroyDebugUtilsMessengerEXT = (PFN_vkDestroyDebugUtilsMessengerEXT)vkGetInstanceProcAddr(*instance, "vkDestroyDebugUtilsMessengerEXT\0");
    assert(vkDestroyDebugUtilsMessengerEXT != NULL);

    vkDestroyDebugUtilsMessengerEXT(*instance, *callback_messenger, NULL);
}

static VKAPI_ATTR VkBool32 VKAPI_CALL vulkanDebugCallback(VkDebugUtilsMessageSeverityFlagBitsEXT messageSeverity, VkDebugUtilsMessageTypeFlagsEXT messageType, const VkDebugUtilsMessengerCallbackDataEXT *pCallbackData, void *pUserData)
{

    // Get severity level as string
    const char *severity = "UNKNOWN";
    if (messageSeverity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_VERBOSE_BIT_EXT)
        severity = "VERBOSE";
    if (messageSeverity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_INFO_BIT_EXT)
        severity = "INFO";
    if (messageSeverity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT)
        severity = "WARNING";
    if (messageSeverity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT)
        severity = "ERROR";

    // Feature detection
    if (strstr(pCallbackData->pMessage, "GPU-Assisted") != NULL)
    {
        printf("[FEATURE DETECT] GPU-Assisted Validation is active | %s: %s\n",
               severity, pCallbackData->pMessage);
    }
    if (strstr(pCallbackData->pMessage, "Synchronization Validation") != NULL)
    {
        printf("[FEATURE DETECT] Synchronization Validation is active | %s: %s\n",
               severity, pCallbackData->pMessage);
    }
    if (strstr(pCallbackData->pMessage, "Best Practices") != NULL)
    {
        printf("[FEATURE DETECT] Best Practices Validation is active | %s: %s\n",
               severity, pCallbackData->pMessage);
    }

    // General message output with formatting based on severity
    if (messageSeverity >= VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT)
    {
        fprintf(stderr, "[%s] %s | msgIDName: %s | msgIDNumber: %d | message: %s\n",
                severity,
                messageType & VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT ? "Validation" : "Performance",
                pCallbackData->pMessageIdName,
                pCallbackData->messageIdNumber,
                pCallbackData->pMessage);
    }

    // More deep checks and analysis here

    // Based on the data received, choose to halt or not halt program
    return VK_FALSE;
};

VkDebugUtilsMessengerEXT *createDebugCallbackForVulkan(const VkInstance *instance)
{
    VkDebugUtilsMessengerCreateInfoEXT debug_callback_info = {
        .sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT,
        .pNext = NULL,
        .messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT |
                           VK_DEBUG_UTILS_MESSAGE_SEVERITY_INFO_BIT_EXT |
                           VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT |
                           VK_DEBUG_UTILS_MESSAGE_SEVERITY_VERBOSE_BIT_EXT,
        .messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT |
                       VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT |
                       VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT,
        .pfnUserCallback = &vulkanDebugCallback,
        .pUserData = NULL,
    };
    VkDebugUtilsMessengerEXT *callback_messenger = NULL;
    callback_messenger = malloc(sizeof(VkDebugUtilsMessengerEXT));
    assert(callback_messenger != NULL);

    PFN_vkCreateDebugUtilsMessengerEXT vkCreateDebugUtilsMessengerEXT = VK_NULL_HANDLE;
    vkCreateDebugUtilsMessengerEXT = (PFN_vkCreateDebugUtilsMessengerEXT)vkGetInstanceProcAddr(*instance, "vkCreateDebugUtilsMessengerEXT\0");
    assert(vkCreateDebugUtilsMessengerEXT != NULL);

    VkResult messenger_creation_result = vkCreateDebugUtilsMessengerEXT(*instance, &debug_callback_info, NULL, callback_messenger);
    assert(messenger_creation_result == VK_SUCCESS);

    return callback_messenger;
}

// Enqueue all GPU resources in a DeviceBufferManager for deferred destruction.
static void deferDestroyDeviceBuffer(DeletionQueue* queue, DeviceBufferManager* dbm)
{
    if (!dbm)
        return;

    // Vertex buffer
    if (dbm->buffer)
        deferDestroyBuffer(queue, *dbm->buffer, *dbm->bufferAlloc);

    // Index buffer
    if (dbm->indexBuffer)
        deferDestroyBuffer(queue, *dbm->indexBuffer, *dbm->indexBufferAlloc);

    // UBOs
    if (dbm->pUbo)
    {
        for (uint32_t i = 0; i < dbm->pUbo->uniformBuffersLen; i++)
            deferDestroyBuffer(queue, dbm->pUbo->uniformBuffers[i], dbm->pUbo->uniformAllocations[i]);
        if (dbm->pUbo->stagingBuffers)
        {
            for (uint32_t i = 0; i < dbm->pUbo->uniformBuffersLen; i++)
                deferDestroyBuffer(queue, dbm->pUbo->stagingBuffers[i], dbm->pUbo->stagingAllocations[i]);
        }
    }

    // SSBOs
    if (dbm->ssbos)
    {
        for (uint32_t i = 0; i < dbm->ssbos->buffersLen; i++)
        {
            if (dbm->ssbos->allocations[i])
                deferDestroyBuffer(queue, dbm->ssbos->buffers[i], dbm->ssbos->allocations[i]);
        }
        if (dbm->ssbos->readbackAlloc)
            deferDestroyBuffer(queue, dbm->ssbos->readbackBuffer, dbm->ssbos->readbackAlloc);
    }
}

// Enqueue every buffer of a per-frame SSBO ring for deferred destruction.
static void deferDestroySSBORing(DeletionQueue* queue, SSBOBufferManager* ring)
{
    if (!ring || !ring->buffers)
        return;
    for (uint32_t i = 0; i < ring->buffersLen; i++)
    {
        if (ring->allocations[i])
            deferDestroyBuffer(queue, ring->buffers[i], ring->allocations[i]);
    }
}

// Free a ring's handle arrays. Call after the deletion queue has destroyed
// the buffers themselves.
static void freeSSBORingArrays(SSBOBufferManager* ring)
{
    if (!ring)
        return;
    free(ring->buffers);
    free(ring->allocations);
    ring->buffers     = NULL;
    ring->allocations = NULL;
    ring->buffersLen  = 0;
}

// Enqueue a CommonImage's VkImage + VmaAllocation for deferred destruction.
static void deferDestroyCommonImage(DeletionQueue* queue, CommonImage* img)
{
    if (img)
        deferDestroyImage(queue, img->image, img->allocation);
}

static void destroyShaderModule(VkDevice device, VkShaderModule** module)
{
    if (*module)
    {
        vkDestroyShaderModule(device, **module, NULL);
        free(*module);
        *module = NULL;
    }
}

void cleanup(DeviceManager *dm, LogicalDevice *ld, DisplayManager *dispM, GraphicPipelineToSurface *gdp, VkDebugUtilsMessengerEXT *logCallback)
{
    vkDeviceWaitIdle(dm->lDevice[dm->deviceIndex]->device);

    // Print VMA suballocation statistics before any resources are freed.
    printVmaStats(ld);

    cleanupSwapChain(dm->lDevice[dm->deviceIndex], ld->displayManager);

    DeletionQueue* dq = &ld->deletionQueue;

    // Enqueue VMA-managed resources for all pipelines into the deletion queue.
    // Pipeline 0: models (gdp)
    deferDestroyDeviceBuffer(dq, dispM->graphicPipeline[0].deviceBuffer);
    if (dispM->graphicPipeline[0].texture && dispM->graphicPipeline[0].texture->common)
        deferDestroyCommonImage(dq, dispM->graphicPipeline[0].texture->common);

    // Per-frame globals UBO (binding 9) — lives on pipeline 0
    if (dispM->graphicPipeline[0].pGlobalsUbo)
    {
        for (uint32_t i = 0; i < dispM->graphicPipeline[0].pGlobalsUbo->uniformBuffersLen; i++)
            deferDestroyBuffer(dq, dispM->graphicPipeline[0].pGlobalsUbo->uniformBuffers[i],
                               dispM->graphicPipeline[0].pGlobalsUbo->uniformAllocations[i]);
    }

    // Pipeline 1: particles (graphics + compute)
    deferDestroyDeviceBuffer(dq, dispM->graphicPipeline[1].deviceBuffer);
    for (uint32_t c = 0; c < dispM->graphicPipeline[1].computePipelineCount; c++)
        deferDestroyDeviceBuffer(dq, dispM->graphicPipeline[1].computeP[c].deviceBuffer);

    // Pipeline 2: light volumes
    deferDestroyDeviceBuffer(dq, dispM->graphicPipeline[2].deviceBuffer);
    // Pipeline 2 compute (light cull): cluster AABB ring lives in
    // deviceBuffer->ssbos; the lightCull output rings live in lightCullResources.
    for (uint32_t c = 0; c < dispM->graphicPipeline[2].computePipelineCount; c++)
    {
        ComputePipeline* cp = &dispM->graphicPipeline[2].computeP[c];
        deferDestroyDeviceBuffer(dq, cp->deviceBuffer);

        LightCullResources* lcr = (LightCullResources*) cp->lightCullResources;
        if (lcr)
        {
            deferDestroySSBORing(dq, &lcr->lightIndexList);
            deferDestroySSBORing(dq, &lcr->lightGrid);
            deferDestroySSBORing(dq, &lcr->globalIndexCount);
        }
    }

    vkDestroyCommandPool(ld->device, gdp->commandPool->graphicsCommandPool, NULL);
    vkDestroyCommandPool(ld->device, gdp->commandPool->transferCommandPool, NULL);
    vkDestroyCommandPool(ld->device, gdp->commandPool->computeCommandPool, NULL);

    for (uint32_t p = 0; p < dispM->graphicsPipelineLen; p++)
    {
        GraphicPipelineToSurface* pipeline = &dispM->graphicPipeline[p];
        vkDestroyPipeline(ld->device, *pipeline->pipeline, NULL);
        vkDestroyPipelineLayout(ld->device, *pipeline->pipelineLayout, NULL);
        destroyShaderModule(ld->device, &pipeline->vertShader);
        destroyShaderModule(ld->device, &pipeline->fragShader);

        for (uint32_t c = 0; c < pipeline->computePipelineCount; c++)
        {
            ComputePipeline* cp = &pipeline->computeP[c];
            if (cp->pipeline)
                vkDestroyPipeline(ld->device, *cp->pipeline, NULL);
            destroyShaderModule(ld->device, &cp->computeShader);
        }
    }

    if (gdp->texture)
    {
        vkDestroyImageView(ld->device, gdp->texture->common->imageView, NULL);
        vkDestroySampler(ld->device, gdp->texture->sampler, NULL);
    }

    destroyFrameSync(&ld->frameSync, ld->device);

    // Flush all deferred deletions (both from the last 1-2 frames and the
    // resources just enqueued above), then free the queue's internal arrays.
    destroyDeletionQueue(dq, ld->device, ld->allocator);

    // Light cull heap side: the GPU buffers are gone now, free the ring arrays,
    // their bindless handle arrays and the owning structs.
    for (uint32_t c = 0; c < dispM->graphicPipeline[2].computePipelineCount; c++)
    {
        ComputePipeline* cp = &dispM->graphicPipeline[2].computeP[c];

        if (cp->deviceBuffer && cp->deviceBuffer->ssbos)
        {
            freeSSBORingArrays(cp->deviceBuffer->ssbos);
            free(cp->deviceBuffer->ssbos);
            cp->deviceBuffer->ssbos = NULL;
        }
        free(cp->bindlessClusterAABBHandles);
        cp->bindlessClusterAABBHandles = NULL;

        LightCullResources* lcr = (LightCullResources*) cp->lightCullResources;
        if (lcr)
        {
            freeSSBORingArrays(&lcr->lightIndexList);
            freeSSBORingArrays(&lcr->lightGrid);
            freeSSBORingArrays(&lcr->globalIndexCount);
            free(lcr->lightIndexListHandles);
            free(lcr->lightGridHandles);
            free(lcr->globalIndexCountHandles);
            free(lcr);
            cp->lightCullResources = NULL;
        }
    }

    // Print VMA suballocation statistics before teardown.
    printVmaStats(ld);

    // A11 — per-pipeline bindless resources (allocated in
    // initBindlessRegistration). Destroy pools first (frees their sets),
    // then free the owning malloc'd arrays. Must happen before
    // perPassLayoutsDestroy because pools were allocated against those
    // layouts.
    //
    // Transform-handle arrays: depth prepass shares model's array (same
    // pointer); free model's once and null both refs.
    GraphicPipelineToSurface* modelGdp    = &dispM->graphicPipeline[0];
    GraphicPipelineToSurface* particleGdp = &dispM->graphicPipeline[1];
    GraphicPipelineToSurface* lightGdp    = &dispM->graphicPipeline[2];
    GraphicPipelineToSurface* depthGdp    = &dispM->graphicPipeline[3];

    GraphicPipelineToSurface* bindlessGdps[] = {modelGdp, particleGdp, lightGdp, depthGdp};
    for (uint32_t i = 0; i < 4; ++i)
    {
        GraphicPipelineToSurface* p = bindlessGdps[i];
        if (p->perPassPool) vkDestroyDescriptorPool(ld->device, p->perPassPool, NULL);
        free(p->perPassSets);
    }
    // depth and model share the transform handle array; free once via model.
    free(modelGdp->bindlessTransformHandles);
    depthGdp->bindlessTransformHandles = NULL;
    modelGdp->bindlessTransformHandles = NULL;
    free(lightGdp->bindlessTransformHandles);
    free(particleGdp->bindlessTransformHandles);

    // Compute pipeline: its own per-pass pool + dedicated pipeline layout.
    for (uint32_t c = 0; c < particleGdp->computePipelineCount; ++c)
    {
        ComputePipeline* cp = &particleGdp->computeP[c];
        if (cp->perPassPool) vkDestroyDescriptorPool(ld->device, cp->perPassPool, NULL);
        free(cp->perPassSets);
        if (cp->pipelineLayout)
        {
            vkDestroyPipelineLayout(ld->device, *cp->pipelineLayout, NULL);
            free(cp->pipelineLayout);
            cp->pipelineLayout = NULL;
        }
    }

    perPassLayoutsDestroy(&ld->perPassLayouts);
    bindlessDestroy(&ld->bindless);

    // VMA allocator must be destroyed after all VMA-managed resources are freed
    // but before vkDestroyDevice — VMA holds internal references to the VkDevice.
    destroyVmaAllocator(ld);

    vkDestroyDevice(ld->device, NULL);

    if (logCallback)
    {
        destroyDebugCallbackForVulkan(dm->instance, dm->logCallback);
    }

    vkDestroySurfaceKHR(*dm->instance, dispM->surface, NULL);
    vkDestroyInstance(*dm->instance, NULL);

    // Each PhysicalDevice slot owns its copy of the VkPhysicalDevice handle.
    for (size_t i = 0; i < dm->phyDeviceLen; i++)
    {
        free(dm->pDevice[i].gpu);
        dm->pDevice[i].gpu = NULL;
    }
}

void createInstance(VkInstance **instance, SDL_Window *window)
{
    *instance = (VkInstance *)malloc(sizeof(VkInstance));

    const VkApplicationInfo app = {
        .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
        .pNext = NULL,
        .pApplicationName = "GrassBox\0",
        .applicationVersion = 0,
        .pEngineName = "GrassBox\0",
        .engineVersion = 0,
        .apiVersion = VK_API_VERSION_1_3,
    };

    uint32_t available_instance_layers_count = 0;
    VkLayerProperties *vulkan_instance_layer_properties;

    VkResult vkEnumInstLayerPropsResult = vkEnumerateInstanceLayerProperties(&available_instance_layers_count, VK_NULL_HANDLE);
    assert(vkEnumInstLayerPropsResult == VK_SUCCESS && available_instance_layers_count > 0);
    vulkan_instance_layer_properties = malloc(sizeof(VkLayerProperties) * available_instance_layers_count);

    VkResult vkEnumInstLayPropResult = vkEnumerateInstanceLayerProperties(&available_instance_layers_count, vulkan_instance_layer_properties);
    assert(vkEnumInstLayPropResult == VK_SUCCESS);
    // Devices TODO: Aqui deberiamos buscar por las extensiones del dipositivo despues de la creación, asegurarnos
    // que soporta, y a
#ifdef RENDERDOC_ENABLED
    char *layers_to_select[2] = {"VK_LAYER_KHRONOS_validation\0", "VK_LAYER_RENDERDOC_Capture\0"};
    const char **actual_layers_selected = malloc(sizeof(char *) * 2);
    actual_layers_selected[0] = malloc(sizeof(char) * 256);
    actual_layers_selected[1] = malloc(sizeof(char) * 256);
#else
    char *layers_to_select[1] = {"VK_LAYER_KHRONOS_validation\0"};
    const char **actual_layers_selected = malloc(sizeof(char *) * 1);
    actual_layers_selected[0] = malloc(sizeof(char) * 256);
#endif

    assert(actual_layers_selected != NULL);

    // TODO esto no sirve pa na me parece a mi
    uint32_t actual_number_layers_selected = 0;
    for (short i = 0; i < available_instance_layers_count; i++)
    {
        // TODO: Cambiar esto cuando se necesite mas de una capa
        if (ARE_STRINGS_EQUAL(vulkan_instance_layer_properties[i].layerName, layers_to_select[0]))
        {
            actual_layers_selected[0] = vulkan_instance_layer_properties[i].layerName;
            actual_number_layers_selected++;
        }
    }
#ifdef RENDERDOC_ENABLED
    actual_layers_selected[actual_number_layers_selected++] = layers_to_select[1];
#endif

    // Probamos con la configuracion de SDL

    uint32_t extensionCountDeb = 0;
    VkExtensionProperties *extensions = NULL;

    // First call to get the number of extensions
    VkResult result = vkEnumerateInstanceExtensionProperties(NULL, &extensionCountDeb, NULL);
    if (result != VK_SUCCESS)
    {
        return;
    }

    // Allocate memory for extensions
    extensions = malloc(extensionCountDeb * sizeof(VkExtensionProperties));
    if (extensions == NULL)
    {
        return;
    }

    // Second call to get the actual extension properties
    result = vkEnumerateInstanceExtensionProperties(NULL, &extensionCountDeb, extensions);
    if (result != VK_SUCCESS)
    {
        free(extensions);
        return;
    }

    uint32_t extensionCount = 0;
    SDL_Vulkan_GetInstanceExtensions(window, &extensionCount, NULL);
    const char **extensionNames = malloc((extensionCount + 2) * sizeof(char *)); // TODO refactor this method to handle memory properly
    SDL_Vulkan_GetInstanceExtensions(window, &extensionCount, extensionNames);

    char *extensionsToSelect[] = {"VK_EXT_debug_utils\0", "VK_KHR_xlib_surface\0"};
    extensionNames[extensionCount++] = extensionsToSelect[0];
#ifndef _WIN32
    extensionNames[extensionCount++] = extensionsToSelect[1];
#endif
    VkValidationFeatureEnableEXT enables[] = {
        VK_VALIDATION_FEATURE_ENABLE_BEST_PRACTICES_EXT,
        VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT,
    };
    VkValidationFeaturesEXT validationFeatures = {
        .sType = VK_STRUCTURE_TYPE_VALIDATION_FEATURES_EXT,
        .enabledValidationFeatureCount = 2,
        .pEnabledValidationFeatures = enables,
        .disabledValidationFeatureCount = 0,
        .pDisabledValidationFeatures = NULL,
        .pNext = NULL,
    };

    VkInstanceCreateInfo instance_info = {
        .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
        .pApplicationInfo = &app,
        .enabledLayerCount = actual_number_layers_selected,
        .ppEnabledLayerNames = (const char *const *)actual_layers_selected,
        .enabledExtensionCount = extensionCount,
        .ppEnabledExtensionNames = (const char *const *)extensionNames,
        .pNext = &validationFeatures,
    };
    // TODO: Para asegurar portabilidad entre sistemas con sdl, leer la direccion de la propia funcion vkGetInstanceProdAddr
    // a traves de SDL en vez de llamarla directamente como hacemos en createDebugCallbackForVulkan
    VkResult debug = vkCreateInstance(&instance_info, NULL, *instance);

    if (debug != VK_SUCCESS)
    {
        exit(EXIT_FAILURE);
    }
    assert(instance != NULL);
}

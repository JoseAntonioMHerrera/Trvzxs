#pragma once

#include <stdint.h>
#include <vulkan/vulkan.h>


typedef uint32_t BindlessHandle;
#define BINDLESS_INVALID UINT32_MAX

// Binding indices inside the global descriptor set (set 0).
#define BINDLESS_SET_INDEX      0u
#define BINDLESS_BINDING_TEXTURES 0u
#define BINDLESS_BINDING_BUFFERS  1u

typedef struct BindlessSystem
{
    VkDevice              device;

    VkDescriptorSetLayout globalLayout;
    VkDescriptorPool      globalPool;
    VkDescriptorSet       globalSet;

    // Texture slot bookkeeping (set 0, binding 0).
    uint32_t              maxTextures;
    uint32_t              textureCount;
    uint32_t*             textureFreeList;
    uint32_t              textureFreeListCount;

    // Storage buffer slot bookkeeping (set 0, binding 1).
    uint32_t              maxBuffers;
    uint32_t              bufferCount;
    uint32_t*             bufferFreeList;
    uint32_t              bufferFreeListCount;
} BindlessSystem;

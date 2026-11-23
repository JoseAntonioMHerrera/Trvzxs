#pragma once

#include <vulkan/vulkan.h>


typedef struct PerPassLayouts
{
    VkDevice              device;
    VkDescriptorSetLayout modelPass;          // binding 0: frame globals UBO
    VkDescriptorSetLayout depthPrepassPass;   // binding 0: frame globals UBO
    VkDescriptorSetLayout lightPass;          // b0 UBO + b1,b2 input attachments
    VkDescriptorSetLayout particleComputePass;// binding 0: delta time UBO
} PerPassLayouts;

void perPassLayoutsCreate(PerPassLayouts* pp, VkDevice device);
void perPassLayoutsDestroy(PerPassLayouts* pp);

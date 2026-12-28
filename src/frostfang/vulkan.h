// Frostfang's 3D: Vulkan as it is used here (plans/jadegate-plan.html, question 14).
//
// As OpenGL is for Jade (src/jade/gl.h): what is used is declared here and nothing else is, with no
// headers or loader library of others'. The names and numbers are those of the Vulkan 1.3
// specification, so that what is written with them reads as Vulkan does anywhere. The system's own
// loader (vulkan-1.dll, libvulkan.so.1) is looked for when a program first draws in 3D, and ff runs
// without it as before where it is not there.
//
// It is all in a namespace of its own: windows.h has names beginning with VK_ too (its keys).
#pragma once

#include <cstddef>
#include <cstdint>

#ifdef _WIN32
#define FF_VKAPI __stdcall
#undef CreateSemaphore  // windows.h's name for another
#else
#define FF_VKAPI
#endif

namespace ww::frostfang::vk {

// ---- Handles ----

// What Vulkan makes: pointers to things of the driver's, null for none. (64-bit machines alone are
// built for, where every one of them is a pointer.)
#define FF_VK_HANDLE(name) using name = struct name##_T*;
FF_VK_HANDLE(VkInstance)
FF_VK_HANDLE(VkPhysicalDevice)
FF_VK_HANDLE(VkDevice)
FF_VK_HANDLE(VkQueue)
FF_VK_HANDLE(VkCommandBuffer)
FF_VK_HANDLE(VkCommandPool)
FF_VK_HANDLE(VkDeviceMemory)
FF_VK_HANDLE(VkImage)
FF_VK_HANDLE(VkImageView)
FF_VK_HANDLE(VkBuffer)
FF_VK_HANDLE(VkFence)
FF_VK_HANDLE(VkSemaphore)
FF_VK_HANDLE(VkShaderModule)
FF_VK_HANDLE(VkPipeline)
FF_VK_HANDLE(VkPipelineLayout)
FF_VK_HANDLE(VkPipelineCache)
FF_VK_HANDLE(VkRenderPass)
FF_VK_HANDLE(VkDescriptorSetLayout)
FF_VK_HANDLE(VkDescriptorPool)
FF_VK_HANDLE(VkDescriptorSet)
FF_VK_HANDLE(VkSampler)
FF_VK_HANDLE(VkBufferView)
FF_VK_HANDLE(VkQueryPool)
#undef FF_VK_HANDLE
static_assert(sizeof(VkImage) == 8, "a 64-bit machine");

using VkFlags = uint32_t;
using VkBool32 = uint32_t;
using VkDeviceSize = uint64_t;
using VkResult = int32_t;
using VkStructureType = int32_t;

const VkResult VK_SUCCESS = 0, VK_TIMEOUT = 2, VK_ERROR_OUT_OF_DEVICE_MEMORY = -2, VK_ERROR_DEVICE_LOST = -4, VK_ERROR_OUT_OF_POOL_MEMORY = -1000069000,
               VK_ERROR_FRAGMENTED_POOL = -12;
const uint32_t VK_API_VERSION_1_3 = (1u << 22) | (3u << 12);
const uint32_t VK_QUEUE_FAMILY_IGNORED = ~0u, VK_QUEUE_FAMILY_EXTERNAL = ~1u;

// ---- What each structure says it is ----

const VkStructureType VK_STRUCTURE_TYPE_APPLICATION_INFO = 0, VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO = 1, VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO = 2,
                      VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO = 3, VK_STRUCTURE_TYPE_SUBMIT_INFO = 4, VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO = 5,
                      VK_STRUCTURE_TYPE_FENCE_CREATE_INFO = 8, VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO = 9, VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO = 11,
                      VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO = 12,
                      VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO = 14, VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO = 15, VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO = 16,
                      VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO = 18, VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO = 19,
                      VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO = 20, VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO = 22,
                      VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO = 23, VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO = 24,
                      VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO = 25, VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO = 26, VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO = 27,
                      VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO = 28, VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO = 29,
                      VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO = 30, VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO = 32,
                      VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO = 33, VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO = 34, VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET = 35,
                      VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO = 39, VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO = 40,
                      VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO = 42, VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER = 45, VK_STRUCTURE_TYPE_MEMORY_BARRIER = 46;
const VkStructureType VK_STRUCTURE_TYPE_RENDERING_INFO = 1000044000, VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO = 1000044001,
                      VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO = 1000044002, VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DYNAMIC_RENDERING_FEATURES = 1000044003,
                      VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2 = 1000059000, VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2 = 1000059001,
                      VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ID_PROPERTIES = 1000071004, VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DEPTH_STENCIL_RESOLVE_PROPERTIES = 1000199000, VK_STRUCTURE_TYPE_EXTERNAL_MEMORY_IMAGE_CREATE_INFO = 1000072001,
                      VK_STRUCTURE_TYPE_EXPORT_MEMORY_ALLOCATE_INFO = 1000072002, VK_STRUCTURE_TYPE_MEMORY_GET_WIN32_HANDLE_INFO_KHR = 1000073003,
                      VK_STRUCTURE_TYPE_MEMORY_GET_FD_INFO_KHR = 1000074002, VK_STRUCTURE_TYPE_EXPORT_SEMAPHORE_CREATE_INFO = 1000077000,
                      VK_STRUCTURE_TYPE_SEMAPHORE_GET_WIN32_HANDLE_INFO_KHR = 1000078003, VK_STRUCTURE_TYPE_SEMAPHORE_GET_FD_INFO_KHR = 1000079001,
                      VK_STRUCTURE_TYPE_MEMORY_DEDICATED_ALLOCATE_INFO = 1000127001;

// ---- Numbers ----

const uint32_t VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU = 1, VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU = 2, VK_PHYSICAL_DEVICE_TYPE_VIRTUAL_GPU = 3,
               VK_PHYSICAL_DEVICE_TYPE_CPU = 4;
const VkFlags VK_QUEUE_GRAPHICS_BIT = 1, VK_QUEUE_COMPUTE_BIT = 2;
const VkFlags VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT = 1, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT = 2, VK_MEMORY_PROPERTY_HOST_COHERENT_BIT = 4,
              VK_MEMORY_PROPERTY_HOST_CACHED_BIT = 8;
const uint32_t VK_FORMAT_UNDEFINED = 0, VK_FORMAT_R8G8B8A8_UNORM = 37, VK_FORMAT_D32_SFLOAT = 126;
const uint32_t VK_IMAGE_TYPE_2D = 1, VK_IMAGE_VIEW_TYPE_2D = 1, VK_IMAGE_TILING_OPTIMAL = 0, VK_SHARING_MODE_EXCLUSIVE = 0;
const VkFlags VK_IMAGE_USAGE_TRANSFER_SRC_BIT = 1, VK_IMAGE_USAGE_TRANSFER_DST_BIT = 2, VK_IMAGE_USAGE_SAMPLED_BIT = 4,
              VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT = 0x10, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT = 0x20;
const uint32_t VK_IMAGE_LAYOUT_UNDEFINED = 0, VK_IMAGE_LAYOUT_GENERAL = 1, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL = 2,
               VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL = 3, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL = 6;
const VkFlags VK_IMAGE_ASPECT_COLOR_BIT = 1, VK_IMAGE_ASPECT_DEPTH_BIT = 2, VK_SAMPLE_COUNT_1_BIT = 1;
const VkFlags VK_RESOLVE_MODE_SAMPLE_ZERO_BIT = 1, VK_RESOLVE_MODE_AVERAGE_BIT = 2, VK_RESOLVE_MODE_MIN_BIT = 4;
const VkFlags VK_BUFFER_USAGE_TRANSFER_SRC_BIT = 1, VK_BUFFER_USAGE_TRANSFER_DST_BIT = 2, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT = 0x20, VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT = 0x100;
const uint32_t VK_DESCRIPTOR_TYPE_STORAGE_BUFFER = 7;
const VkFlags VK_SHADER_STAGE_VERTEX_BIT = 1, VK_SHADER_STAGE_FRAGMENT_BIT = 0x10, VK_SHADER_STAGE_COMPUTE_BIT = 0x20;
const uint32_t VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST = 3, VK_DYNAMIC_STATE_VIEWPORT = 0, VK_DYNAMIC_STATE_SCISSOR = 1;
const uint32_t VK_BLEND_FACTOR_ONE = 1, VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA = 7;
const uint32_t VK_ATTACHMENT_LOAD_OP_LOAD = 0, VK_ATTACHMENT_LOAD_OP_CLEAR = 1, VK_ATTACHMENT_STORE_OP_STORE = 0, VK_ATTACHMENT_STORE_OP_DONT_CARE = 1;
const uint32_t VK_COMPARE_OP_GREATER_OR_EQUAL = 6, VK_QUERY_TYPE_TIMESTAMP = 2;
const VkFlags VK_QUERY_RESULT_64_BIT = 1;
const uint32_t VK_PIPELINE_BIND_POINT_GRAPHICS = 0, VK_PIPELINE_BIND_POINT_COMPUTE = 1, VK_COMMAND_BUFFER_LEVEL_PRIMARY = 0;
const VkFlags VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT = 2, VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT = 1, VK_FENCE_CREATE_SIGNALED_BIT = 1;
const VkFlags VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT = 1, VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT = 0x100, VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT = 0x200,
              VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT = 0x400, VK_PIPELINE_STAGE_TRANSFER_BIT = 0x1000,
              VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT = 0x2000, VK_PIPELINE_STAGE_HOST_BIT = 0x4000, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT = 0x10000;
const VkFlags VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT = 0x200, VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT = 0x400;
const VkFlags VK_ACCESS_COLOR_ATTACHMENT_READ_BIT = 0x80, VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT = 0x100, VK_ACCESS_TRANSFER_READ_BIT = 0x800,
              VK_ACCESS_TRANSFER_WRITE_BIT = 0x1000, VK_ACCESS_HOST_READ_BIT = 0x2000, VK_ACCESS_MEMORY_READ_BIT = 0x8000, VK_ACCESS_MEMORY_WRITE_BIT = 0x10000;
#ifdef _WIN32
const VkFlags kSharedHandle = 2;  // VK_EXTERNAL_MEMORY_HANDLE_TYPE_OPAQUE_WIN32_BIT, and the same for semaphores
#else
const VkFlags kSharedHandle = 1;  // ..._OPAQUE_FD_BIT
#endif

// ---- Structures ----

struct VkExtent2D {
    uint32_t width, height;
};
struct VkExtent3D {
    uint32_t width, height, depth;
};
struct VkOffset2D {
    int32_t x, y;
};
struct VkOffset3D {
    int32_t x, y, z;
};
struct VkRect2D {
    VkOffset2D offset;
    VkExtent2D extent;
};
struct VkViewport {
    float x, y, width, height, minDepth, maxDepth;
};
struct VkExtensionProperties {
    char extensionName[256];
    uint32_t specVersion;
};
struct VkApplicationInfo {
    VkStructureType sType;
    const void* pNext;
    const char* pApplicationName;
    uint32_t applicationVersion;
    const char* pEngineName;
    uint32_t engineVersion;
    uint32_t apiVersion;
};
struct VkInstanceCreateInfo {
    VkStructureType sType;
    const void* pNext;
    VkFlags flags;
    const VkApplicationInfo* pApplicationInfo;
    uint32_t enabledLayerCount;
    const char* const* ppEnabledLayerNames;
    uint32_t enabledExtensionCount;
    const char* const* ppEnabledExtensionNames;
};
// VkPhysicalDeviceLimits, of which what is not read here goes by its size: up to timestampPeriod.
struct VkPhysicalDeviceLimits {
    uint32_t images[7];
    uint32_t maxStorageBufferRange;
    uint32_t others[46];
    uint32_t maxComputeSharedMemorySize;
    uint32_t maxComputeWorkGroupCount[3];
    uint32_t maxComputeWorkGroupInvocations;
    uint32_t maxComputeWorkGroupSize[3];
    uint32_t precisions[32];
    VkFlags framebufferColorSampleCounts, framebufferDepthSampleCounts;
    uint32_t samples[10];
    float timestampPeriod;  // nanoseconds
};
static_assert(offsetof(VkPhysicalDeviceLimits, framebufferColorSampleCounts) == 376 && offsetof(VkPhysicalDeviceLimits, timestampPeriod) == 424, "as Vulkan has it");
static_assert(offsetof(VkPhysicalDeviceLimits, maxComputeSharedMemorySize) == 216, "as Vulkan has it");
// VkPhysicalDeviceProperties, of which only the beginning is read: its limits and what follows them
// are room (the whole is 824 bytes, which the driver writes).
struct VkPhysicalDeviceProperties {
    uint32_t apiVersion, driverVersion, vendorID, deviceID, deviceType;
    char deviceName[256];
    uint8_t pipelineCacheUUID[16];
    union alignas(8) {
        VkPhysicalDeviceLimits limits;
        uint8_t limitsAndSparse[528];
    };
};
static_assert(sizeof(VkPhysicalDeviceProperties) == 824, "as Vulkan has it");
struct VkPhysicalDeviceProperties2 {
    VkStructureType sType;
    void* pNext;
    VkPhysicalDeviceProperties properties;
};
struct VkPhysicalDeviceDepthStencilResolveProperties {
    VkStructureType sType;
    void* pNext;
    VkFlags supportedDepthResolveModes;
    VkFlags supportedStencilResolveModes;
    VkBool32 independentResolveNone;
    VkBool32 independentResolve;
};
struct VkPhysicalDeviceIDProperties {
    VkStructureType sType;
    void* pNext;
    uint8_t deviceUUID[16];
    uint8_t driverUUID[16];
    uint8_t deviceLUID[8];
    uint32_t deviceNodeMask;
    VkBool32 deviceLUIDValid;
};
// Its 55 yes-or-noes are not looked at.
struct VkPhysicalDeviceFeatures2 {
    VkStructureType sType;
    void* pNext;
    VkBool32 features[55];
};
// The first of VkPhysicalDeviceFeatures, and the others by their number.
struct VkPhysicalDeviceFeatures {
    VkBool32 robustBufferAccess;
    VkBool32 others[54];
};
struct VkPhysicalDeviceDynamicRenderingFeatures {
    VkStructureType sType;
    void* pNext;
    VkBool32 dynamicRendering;
};
struct VkQueueFamilyProperties {
    VkFlags queueFlags;
    uint32_t queueCount;
    uint32_t timestampValidBits;
    VkExtent3D minImageTransferGranularity;
};
struct VkMemoryType {
    VkFlags propertyFlags;
    uint32_t heapIndex;
};
struct VkMemoryHeap {
    VkDeviceSize size;
    VkFlags flags;
};
struct VkPhysicalDeviceMemoryProperties {
    uint32_t memoryTypeCount;
    VkMemoryType memoryTypes[32];
    uint32_t memoryHeapCount;
    VkMemoryHeap memoryHeaps[16];
};
struct VkDeviceQueueCreateInfo {
    VkStructureType sType;
    const void* pNext;
    VkFlags flags;
    uint32_t queueFamilyIndex;
    uint32_t queueCount;
    const float* pQueuePriorities;
};
struct VkDeviceCreateInfo {
    VkStructureType sType;
    const void* pNext;
    VkFlags flags;
    uint32_t queueCreateInfoCount;
    const VkDeviceQueueCreateInfo* pQueueCreateInfos;
    uint32_t enabledLayerCount;
    const char* const* ppEnabledLayerNames;
    uint32_t enabledExtensionCount;
    const char* const* ppEnabledExtensionNames;
    const VkPhysicalDeviceFeatures* pEnabledFeatures;
};
struct VkMemoryRequirements {
    VkDeviceSize size, alignment;
    uint32_t memoryTypeBits;
};
struct VkMemoryAllocateInfo {
    VkStructureType sType;
    const void* pNext;
    VkDeviceSize allocationSize;
    uint32_t memoryTypeIndex;
};
struct VkMemoryDedicatedAllocateInfo {
    VkStructureType sType;
    const void* pNext;
    VkImage image;
    VkBuffer buffer;
};
struct VkExportMemoryAllocateInfo {
    VkStructureType sType;
    const void* pNext;
    VkFlags handleTypes;
};
struct VkExternalMemoryImageCreateInfo {
    VkStructureType sType;
    const void* pNext;
    VkFlags handleTypes;
};
struct VkExportSemaphoreCreateInfo {
    VkStructureType sType;
    const void* pNext;
    VkFlags handleTypes;
};
// VkMemoryGetWin32HandleInfoKHR and VkMemoryGetFdInfoKHR, which are alike.
struct VkMemoryGetHandleInfo {
    VkStructureType sType;
    const void* pNext;
    VkDeviceMemory memory;
    VkFlags handleType;
};
struct VkSemaphoreGetHandleInfo {
    VkStructureType sType;
    const void* pNext;
    VkSemaphore semaphore;
    VkFlags handleType;
};
struct VkImageCreateInfo {
    VkStructureType sType;
    const void* pNext;
    VkFlags flags;
    uint32_t imageType;
    uint32_t format;
    VkExtent3D extent;
    uint32_t mipLevels, arrayLayers;
    VkFlags samples;
    uint32_t tiling;
    VkFlags usage;
    uint32_t sharingMode;
    uint32_t queueFamilyIndexCount;
    const uint32_t* pQueueFamilyIndices;
    uint32_t initialLayout;
};
struct VkComponentMapping {
    uint32_t r, g, b, a;
};
struct VkImageSubresourceRange {
    VkFlags aspectMask;
    uint32_t baseMipLevel, levelCount, baseArrayLayer, layerCount;
};
struct VkImageViewCreateInfo {
    VkStructureType sType;
    const void* pNext;
    VkFlags flags;
    VkImage image;
    uint32_t viewType;
    uint32_t format;
    VkComponentMapping components;
    VkImageSubresourceRange subresourceRange;
};
struct VkBufferCreateInfo {
    VkStructureType sType;
    const void* pNext;
    VkFlags flags;
    VkDeviceSize size;
    VkFlags usage;
    uint32_t sharingMode;
    uint32_t queueFamilyIndexCount;
    const uint32_t* pQueueFamilyIndices;
};
struct VkBufferCopy {
    VkDeviceSize srcOffset, dstOffset, size;
};
struct VkDescriptorSetLayoutBinding {
    uint32_t binding, descriptorType, descriptorCount;
    VkFlags stageFlags;
    const VkSampler* pImmutableSamplers;
};
struct VkDescriptorSetLayoutCreateInfo {
    VkStructureType sType;
    const void* pNext;
    VkFlags flags;
    uint32_t bindingCount;
    const VkDescriptorSetLayoutBinding* pBindings;
};
struct VkDescriptorPoolSize {
    uint32_t type, descriptorCount;
};
struct VkDescriptorPoolCreateInfo {
    VkStructureType sType;
    const void* pNext;
    VkFlags flags;
    uint32_t maxSets;
    uint32_t poolSizeCount;
    const VkDescriptorPoolSize* pPoolSizes;
};
struct VkDescriptorSetAllocateInfo {
    VkStructureType sType;
    const void* pNext;
    VkDescriptorPool descriptorPool;
    uint32_t descriptorSetCount;
    const VkDescriptorSetLayout* pSetLayouts;
};
struct VkDescriptorBufferInfo {
    VkBuffer buffer;
    VkDeviceSize offset, range;
};
struct VkWriteDescriptorSet {
    VkStructureType sType;
    const void* pNext;
    VkDescriptorSet dstSet;
    uint32_t dstBinding, dstArrayElement, descriptorCount, descriptorType;
    const void* pImageInfo;
    const VkDescriptorBufferInfo* pBufferInfo;
    const VkBufferView* pTexelBufferView;
};
struct VkImageSubresourceLayers {
    VkFlags aspectMask;
    uint32_t mipLevel, baseArrayLayer, layerCount;
};
struct VkBufferImageCopy {
    VkDeviceSize bufferOffset;
    uint32_t bufferRowLength, bufferImageHeight;
    VkImageSubresourceLayers imageSubresource;
    VkOffset3D imageOffset;
    VkExtent3D imageExtent;
};
struct VkShaderModuleCreateInfo {
    VkStructureType sType;
    const void* pNext;
    VkFlags flags;
    size_t codeSize;
    const uint32_t* pCode;
};
struct VkPushConstantRange {
    VkFlags stageFlags;
    uint32_t offset, size;
};
struct VkPipelineLayoutCreateInfo {
    VkStructureType sType;
    const void* pNext;
    VkFlags flags;
    uint32_t setLayoutCount;
    const VkDescriptorSetLayout* pSetLayouts;
    uint32_t pushConstantRangeCount;
    const VkPushConstantRange* pPushConstantRanges;
};
struct VkPipelineShaderStageCreateInfo {
    VkStructureType sType;
    const void* pNext;
    VkFlags flags;
    VkFlags stage;
    VkShaderModule module;
    const char* pName;
    const void* pSpecializationInfo;
};
struct VkPipelineVertexInputStateCreateInfo {
    VkStructureType sType;
    const void* pNext;
    VkFlags flags;
    uint32_t vertexBindingDescriptionCount;
    const void* pVertexBindingDescriptions;
    uint32_t vertexAttributeDescriptionCount;
    const void* pVertexAttributeDescriptions;
};
struct VkPipelineInputAssemblyStateCreateInfo {
    VkStructureType sType;
    const void* pNext;
    VkFlags flags;
    uint32_t topology;
    VkBool32 primitiveRestartEnable;
};
struct VkPipelineViewportStateCreateInfo {
    VkStructureType sType;
    const void* pNext;
    VkFlags flags;
    uint32_t viewportCount;
    const VkViewport* pViewports;
    uint32_t scissorCount;
    const VkRect2D* pScissors;
};
struct VkPipelineRasterizationStateCreateInfo {
    VkStructureType sType;
    const void* pNext;
    VkFlags flags;
    VkBool32 depthClampEnable, rasterizerDiscardEnable;
    uint32_t polygonMode;
    VkFlags cullMode;
    uint32_t frontFace;
    VkBool32 depthBiasEnable;
    float depthBiasConstantFactor, depthBiasClamp, depthBiasSlopeFactor, lineWidth;
};
struct VkPipelineMultisampleStateCreateInfo {
    VkStructureType sType;
    const void* pNext;
    VkFlags flags;
    VkFlags rasterizationSamples;
    VkBool32 sampleShadingEnable;
    float minSampleShading;
    const uint32_t* pSampleMask;
    VkBool32 alphaToCoverageEnable, alphaToOneEnable;
};
struct VkStencilOpState {
    uint32_t failOp, passOp, depthFailOp, compareOp, compareMask, writeMask, reference;
};
struct VkPipelineDepthStencilStateCreateInfo {
    VkStructureType sType;
    const void* pNext;
    VkFlags flags;
    VkBool32 depthTestEnable, depthWriteEnable;
    uint32_t depthCompareOp;
    VkBool32 depthBoundsTestEnable, stencilTestEnable;
    VkStencilOpState front, back;
    float minDepthBounds, maxDepthBounds;
};
struct VkQueryPoolCreateInfo {
    VkStructureType sType;
    const void* pNext;
    VkFlags flags;
    uint32_t queryType;
    uint32_t queryCount;
    VkFlags pipelineStatistics;
};
struct VkPipelineColorBlendAttachmentState {
    VkBool32 blendEnable;
    uint32_t srcColorBlendFactor, dstColorBlendFactor, colorBlendOp, srcAlphaBlendFactor, dstAlphaBlendFactor, alphaBlendOp;
    VkFlags colorWriteMask;
};
struct VkPipelineColorBlendStateCreateInfo {
    VkStructureType sType;
    const void* pNext;
    VkFlags flags;
    VkBool32 logicOpEnable;
    uint32_t logicOp;
    uint32_t attachmentCount;
    const VkPipelineColorBlendAttachmentState* pAttachments;
    float blendConstants[4];
};
struct VkPipelineDynamicStateCreateInfo {
    VkStructureType sType;
    const void* pNext;
    VkFlags flags;
    uint32_t dynamicStateCount;
    const uint32_t* pDynamicStates;
};
struct VkPipelineRenderingCreateInfo {
    VkStructureType sType;
    const void* pNext;
    uint32_t viewMask;
    uint32_t colorAttachmentCount;
    const uint32_t* pColorAttachmentFormats;
    uint32_t depthAttachmentFormat, stencilAttachmentFormat;
};
struct VkGraphicsPipelineCreateInfo {
    VkStructureType sType;
    const void* pNext;
    VkFlags flags;
    uint32_t stageCount;
    const VkPipelineShaderStageCreateInfo* pStages;
    const VkPipelineVertexInputStateCreateInfo* pVertexInputState;
    const VkPipelineInputAssemblyStateCreateInfo* pInputAssemblyState;
    const void* pTessellationState;
    const VkPipelineViewportStateCreateInfo* pViewportState;
    const VkPipelineRasterizationStateCreateInfo* pRasterizationState;
    const VkPipelineMultisampleStateCreateInfo* pMultisampleState;
    const VkPipelineDepthStencilStateCreateInfo* pDepthStencilState;
    const VkPipelineColorBlendStateCreateInfo* pColorBlendState;
    const VkPipelineDynamicStateCreateInfo* pDynamicState;
    VkPipelineLayout layout;
    VkRenderPass renderPass;
    uint32_t subpass;
    VkPipeline basePipelineHandle;
    int32_t basePipelineIndex;
};
struct VkComputePipelineCreateInfo {
    VkStructureType sType;
    const void* pNext;
    VkFlags flags;
    VkPipelineShaderStageCreateInfo stage;
    VkPipelineLayout layout;
    VkPipeline basePipelineHandle;
    int32_t basePipelineIndex;
};
struct VkCommandPoolCreateInfo {
    VkStructureType sType;
    const void* pNext;
    VkFlags flags;
    uint32_t queueFamilyIndex;
};
struct VkCommandBufferAllocateInfo {
    VkStructureType sType;
    const void* pNext;
    VkCommandPool commandPool;
    uint32_t level;
    uint32_t commandBufferCount;
};
struct VkCommandBufferBeginInfo {
    VkStructureType sType;
    const void* pNext;
    VkFlags flags;
    const void* pInheritanceInfo;
};
// VkFenceCreateInfo and VkSemaphoreCreateInfo, which are alike.
struct VkFlagsCreateInfo {
    VkStructureType sType;
    const void* pNext;
    VkFlags flags;
};
struct VkImageMemoryBarrier {
    VkStructureType sType;
    const void* pNext;
    VkFlags srcAccessMask, dstAccessMask;
    uint32_t oldLayout, newLayout;
    uint32_t srcQueueFamilyIndex, dstQueueFamilyIndex;
    VkImage image;
    VkImageSubresourceRange subresourceRange;
};
struct VkMemoryBarrier {
    VkStructureType sType;
    const void* pNext;
    VkFlags srcAccessMask, dstAccessMask;
};
// A colour, or, first, how near.
struct VkClearValue {
    float color[4];
};
struct VkRenderingAttachmentInfo {
    VkStructureType sType;
    const void* pNext;
    VkImageView imageView;
    uint32_t imageLayout;
    VkFlags resolveMode;
    VkImageView resolveImageView;
    uint32_t resolveImageLayout;
    uint32_t loadOp, storeOp;
    VkClearValue clearValue;
};
struct VkRenderingInfo {
    VkStructureType sType;
    const void* pNext;
    VkFlags flags;
    VkRect2D renderArea;
    uint32_t layerCount;
    uint32_t viewMask;
    uint32_t colorAttachmentCount;
    const VkRenderingAttachmentInfo* pColorAttachments;
    const VkRenderingAttachmentInfo* pDepthAttachment;
    const VkRenderingAttachmentInfo* pStencilAttachment;
};
struct VkSubmitInfo {
    VkStructureType sType;
    const void* pNext;
    uint32_t waitSemaphoreCount;
    const VkSemaphore* pWaitSemaphores;
    const VkFlags* pWaitDstStageMask;
    uint32_t commandBufferCount;
    const VkCommandBuffer* pCommandBuffers;
    uint32_t signalSemaphoreCount;
    const VkSemaphore* pSignalSemaphores;
};

// ---- Functions ----

using Function = void(FF_VKAPI*)();
using GetInstanceProcAddr = Function(FF_VKAPI*)(VkInstance, const char*);
using GetDeviceProcAddr = Function(FF_VKAPI*)(VkDevice, const char*);
using Allocator = const void*;  // always null: the driver's own

// Each function used, its name without its vk and what it is: those got with no instance, with the
// instance, and with the device. The last, of the extensions, are null where the device has not.
#define FF_VK_GLOBAL(F)                                                                            \
    F(EnumerateInstanceVersion, VkResult, (uint32_t*))                                             \
    F(CreateInstance, VkResult, (const VkInstanceCreateInfo*, Allocator, VkInstance*))
#define FF_VK_INSTANCE(F)                                                                                               \
    F(DestroyInstance, void, (VkInstance, Allocator))                                                                   \
    F(EnumeratePhysicalDevices, VkResult, (VkInstance, uint32_t*, VkPhysicalDevice*))                                   \
    F(GetPhysicalDeviceProperties2, void, (VkPhysicalDevice, VkPhysicalDeviceProperties2*))                             \
    F(GetPhysicalDeviceFeatures2, void, (VkPhysicalDevice, VkPhysicalDeviceFeatures2*))                                 \
    F(GetPhysicalDeviceQueueFamilyProperties, void, (VkPhysicalDevice, uint32_t*, VkQueueFamilyProperties*))            \
    F(GetPhysicalDeviceMemoryProperties, void, (VkPhysicalDevice, VkPhysicalDeviceMemoryProperties*))                   \
    F(EnumerateDeviceExtensionProperties, VkResult, (VkPhysicalDevice, const char*, uint32_t*, VkExtensionProperties*)) \
    F(CreateDevice, VkResult, (VkPhysicalDevice, const VkDeviceCreateInfo*, Allocator, VkDevice*))
#define FF_VK_DEVICE(F)                                                                                                                              \
    F(GetDeviceQueue, void, (VkDevice, uint32_t, uint32_t, VkQueue*))                                                                                \
    F(DeviceWaitIdle, VkResult, (VkDevice))                                                                                                          \
    F(CreateCommandPool, VkResult, (VkDevice, const VkCommandPoolCreateInfo*, Allocator, VkCommandPool*))                                            \
    F(AllocateCommandBuffers, VkResult, (VkDevice, const VkCommandBufferAllocateInfo*, VkCommandBuffer*))                                            \
    F(BeginCommandBuffer, VkResult, (VkCommandBuffer, const VkCommandBufferBeginInfo*))                                                              \
    F(EndCommandBuffer, VkResult, (VkCommandBuffer))                                                                                                 \
    F(QueueSubmit, VkResult, (VkQueue, uint32_t, const VkSubmitInfo*, VkFence))                                                                      \
    F(CreateFence, VkResult, (VkDevice, const VkFlagsCreateInfo*, Allocator, VkFence*))                                                              \
    F(WaitForFences, VkResult, (VkDevice, uint32_t, const VkFence*, VkBool32, uint64_t))                                                             \
    F(ResetFences, VkResult, (VkDevice, uint32_t, const VkFence*))                                                                                   \
    F(CreateSemaphore, VkResult, (VkDevice, const VkFlagsCreateInfo*, Allocator, VkSemaphore*))                                                      \
    F(DestroySemaphore, void, (VkDevice, VkSemaphore, Allocator))                                                                                    \
    F(CreateImage, VkResult, (VkDevice, const VkImageCreateInfo*, Allocator, VkImage*))                                                              \
    F(DestroyImage, void, (VkDevice, VkImage, Allocator))                                                                                            \
    F(GetImageMemoryRequirements, void, (VkDevice, VkImage, VkMemoryRequirements*))                                                                  \
    F(BindImageMemory, VkResult, (VkDevice, VkImage, VkDeviceMemory, VkDeviceSize))                                                                  \
    F(CreateImageView, VkResult, (VkDevice, const VkImageViewCreateInfo*, Allocator, VkImageView*))                                                  \
    F(DestroyImageView, void, (VkDevice, VkImageView, Allocator))                                                                                    \
    F(CreateBuffer, VkResult, (VkDevice, const VkBufferCreateInfo*, Allocator, VkBuffer*))                                                           \
    F(DestroyBuffer, void, (VkDevice, VkBuffer, Allocator))                                                                                          \
    F(GetBufferMemoryRequirements, void, (VkDevice, VkBuffer, VkMemoryRequirements*))                                                                \
    F(BindBufferMemory, VkResult, (VkDevice, VkBuffer, VkDeviceMemory, VkDeviceSize))                                                                \
    F(AllocateMemory, VkResult, (VkDevice, const VkMemoryAllocateInfo*, Allocator, VkDeviceMemory*))                                                 \
    F(FreeMemory, void, (VkDevice, VkDeviceMemory, Allocator))                                                                                       \
    F(MapMemory, VkResult, (VkDevice, VkDeviceMemory, VkDeviceSize, VkDeviceSize, VkFlags, void**))                                                  \
    F(CreateShaderModule, VkResult, (VkDevice, const VkShaderModuleCreateInfo*, Allocator, VkShaderModule*))                                         \
    F(DestroyShaderModule, void, (VkDevice, VkShaderModule, Allocator))                                                                              \
    F(CreatePipelineLayout, VkResult, (VkDevice, const VkPipelineLayoutCreateInfo*, Allocator, VkPipelineLayout*))                                   \
    F(CreateGraphicsPipelines, VkResult, (VkDevice, VkPipelineCache, uint32_t, const VkGraphicsPipelineCreateInfo*, Allocator, VkPipeline*))         \
    F(CreateComputePipelines, VkResult, (VkDevice, VkPipelineCache, uint32_t, const VkComputePipelineCreateInfo*, Allocator, VkPipeline*))               \
    F(CreateDescriptorSetLayout, VkResult, (VkDevice, const VkDescriptorSetLayoutCreateInfo*, Allocator, VkDescriptorSetLayout*))                        \
    F(CreateDescriptorPool, VkResult, (VkDevice, const VkDescriptorPoolCreateInfo*, Allocator, VkDescriptorPool*))                                       \
    F(ResetDescriptorPool, VkResult, (VkDevice, VkDescriptorPool, VkFlags))                                                                              \
    F(AllocateDescriptorSets, VkResult, (VkDevice, const VkDescriptorSetAllocateInfo*, VkDescriptorSet*))                                                \
    F(UpdateDescriptorSets, void, (VkDevice, uint32_t, const VkWriteDescriptorSet*, uint32_t, const void*))                                              \
    F(CmdBindDescriptorSets, void, (VkCommandBuffer, uint32_t, VkPipelineLayout, uint32_t, uint32_t, const VkDescriptorSet*, uint32_t, const uint32_t*)) \
    F(CmdDispatch, void, (VkCommandBuffer, uint32_t, uint32_t, uint32_t))                                                                                \
    F(CmdCopyBuffer, void, (VkCommandBuffer, VkBuffer, VkBuffer, uint32_t, const VkBufferCopy*))                                                         \
    F(CmdFillBuffer, void, (VkCommandBuffer, VkBuffer, VkDeviceSize, VkDeviceSize, uint32_t))                                                            \
    F(DestroyPipeline, void, (VkDevice, VkPipeline, Allocator))                                                                                      \
    F(CmdPipelineBarrier, void, (VkCommandBuffer, VkFlags, VkFlags, VkFlags, uint32_t, const VkMemoryBarrier*, uint32_t, const void*, uint32_t,      \
                                 const VkImageMemoryBarrier*))                                                                                       \
    F(CmdBeginRendering, void, (VkCommandBuffer, const VkRenderingInfo*))                                                                            \
    F(CmdEndRendering, void, (VkCommandBuffer))                                                                                                      \
    F(CmdSetViewport, void, (VkCommandBuffer, uint32_t, uint32_t, const VkViewport*))                                                                \
    F(CmdSetScissor, void, (VkCommandBuffer, uint32_t, uint32_t, const VkRect2D*))                                                                   \
    F(CmdBindPipeline, void, (VkCommandBuffer, uint32_t, VkPipeline))                                                                                \
    F(CmdPushConstants, void, (VkCommandBuffer, VkPipelineLayout, VkFlags, uint32_t, uint32_t, const void*))                                         \
    F(CmdDraw, void, (VkCommandBuffer, uint32_t, uint32_t, uint32_t, uint32_t))                                                                      \
    F(CmdDrawIndirect, void, (VkCommandBuffer, VkBuffer, VkDeviceSize, uint32_t, uint32_t))                                                              \
    F(CmdDispatchIndirect, void, (VkCommandBuffer, VkBuffer, VkDeviceSize))                                                                              \
    F(CreateQueryPool, VkResult, (VkDevice, const VkQueryPoolCreateInfo*, Allocator, VkQueryPool*))                                                      \
    F(CmdResetQueryPool, void, (VkCommandBuffer, VkQueryPool, uint32_t, uint32_t))                                                                       \
    F(CmdWriteTimestamp, void, (VkCommandBuffer, VkFlags, VkQueryPool, uint32_t))                                                                        \
    F(GetQueryPoolResults, VkResult, (VkDevice, VkQueryPool, uint32_t, uint32_t, size_t, void*, VkDeviceSize, VkFlags))                                  \
    F(CmdCopyImageToBuffer, void, (VkCommandBuffer, VkImage, uint32_t, VkBuffer, uint32_t, const VkBufferImageCopy*))
#ifdef _WIN32
#define FF_VK_SHARING(F)                                                                              \
    F(GetMemoryWin32HandleKHR, VkResult, (VkDevice, const VkMemoryGetHandleInfo*, void**))            \
    F(GetSemaphoreWin32HandleKHR, VkResult, (VkDevice, const VkSemaphoreGetHandleInfo*, void**))
#else
#define FF_VK_SHARING(F)                                                                    \
    F(GetMemoryFdKHR, VkResult, (VkDevice, const VkMemoryGetHandleInfo*, int*))             \
    F(GetSemaphoreFdKHR, VkResult, (VkDevice, const VkSemaphoreGetHandleInfo*, int*))
#endif

struct Api {
#define FF_VK_MEMBER(name, result, args) result(FF_VKAPI* name) args = nullptr;
    FF_VK_GLOBAL(FF_VK_MEMBER)
    FF_VK_INSTANCE(FF_VK_MEMBER)
    FF_VK_DEVICE(FF_VK_MEMBER)
    FF_VK_SHARING(FF_VK_MEMBER)
#undef FF_VK_MEMBER
};

}  // namespace ww::frostfang::vk

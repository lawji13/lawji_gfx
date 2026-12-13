#ifndef LJI_GFX_VKUTILS_H
#define LJI_GFX_VKUTILS_H
#include "lji_gfx.h"
#include <vulkan/vulkan.h>
#include <stdio.h>
#include <stdint.h>

static inline VkQueueFlags convert_queue_flags(uint32_t flags)
{
  VkQueueFlags vk_flags = 0;
  for (uint32_t i = 0; i < 32; ++i) {
    if (!(flags & (1u << i))) { continue; }
    switch (1u << i) {
    case GRAPHICS_QUEUE:
      vk_flags |= VK_QUEUE_GRAPHICS_BIT;
      break;
    case COMPUTE_QUEUE:
      vk_flags |= VK_QUEUE_COMPUTE_BIT;
      break;
    case TRANSFER_QUEUE:
      vk_flags |= VK_QUEUE_TRANSFER_BIT;
      break;
    default:
      continue;
    }
  }
  return vk_flags;
}

static inline VkBufferUsageFlags convert_buffer_flags(uint32_t flags)
{
  VkBufferUsageFlags vk_flags = 0;
  for (uint32_t i = 0; i < 32; ++i) {
    if (!(flags & (1u << i))) { continue; }
    switch (1u << i) {
    case TRANSFER_SRC:
      vk_flags |= VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
      break;
    case TRANSFER_DST:
      vk_flags |= VK_BUFFER_USAGE_TRANSFER_DST_BIT;
      break;
    case VERTEX:
      vk_flags |= VK_BUFFER_USAGE_VERTEX_BUFFER_BIT;
      break;
    case INDEX:
      vk_flags = VK_BUFFER_USAGE_INDEX_BUFFER_BIT;
      break;
    case SHADER_DEVICE_ADDRESS:
      vk_flags |= VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT;
      break;
    default:
      continue;
    }
  }
  return vk_flags;
}

static inline uint32_t find_memory(VkPhysicalDevice *physical_device, uint32_t mem_type, uint32_t mem_flags)
{
  VkPhysicalDeviceMemoryProperties mem_props;
  vkGetPhysicalDeviceMemoryProperties(*physical_device, &mem_props);
  
  for (uint32_t i = 0; i < mem_props.memoryTypeCount; ++i) {
    if ((mem_type & (1u << i))) {
      if ((mem_props.memoryTypes[i].propertyFlags & mem_flags) == mem_flags) {
        return i;
      }
    }
  }

  fprintf(stderr, "ERROR: Failed to find suitable memory\n");
  return UINT32_MAX;
}

#endif // LJI_GFX_VKUTILS_H

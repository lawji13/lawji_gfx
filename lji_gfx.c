#include "lji_gfx.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _DEBUG
static const char *validation_layers[] = {"VK_LAYER_KHRONOS_validation"};
#endif
static const char *device_extensions[] = {VK_KHR_SWAPCHAIN_EXTENSION_NAME, VK_KHR_SHADER_NON_SEMANTIC_INFO_EXTENSION_NAME};

struct lji_gfx_Context {
  const char *app_name;
  VkInstance instance;
  VkSurfaceKHR surface;
  VkQueueFlags requested_queues;
  VkQueue queue;
  uint32_t queue_families_index;
  VkPhysicalDevice physical_device;
  VkDevice logical_device;
};

static lji_gfx_Context *create_instance(const char *app_name);
static bool select_physical_device(lji_gfx_Context *ctx);
static bool create_logical_device(lji_gfx_Context *ctx);

lji_gfx_Context *lji_gfx_create_context(const char *app_name)
{
  return create_instance(app_name);
}

bool lji_gfx_context_init(lji_gfx_Context *ctx, VkSurfaceKHR surface, uint32_t requested_queues) {
  if (VK_NULL_HANDLE == surface) {
    fprintf(stderr, "ERROR: Surface was NULL\n");
    return false;
  }

  ctx->surface = surface;

  VkQueueFlags queue_flags = VK_QUEUE_GRAPHICS_BIT;
  queue_flags |= requested_queues; //TODO right now lji_gfx_Queue_Type lines up but should not rely on this
  ctx->requested_queues = queue_flags;
  if (!select_physical_device(ctx)) {
    fprintf(stderr, "ERROR: Could not find suitable GPU device\n");
    return false;
  }

  if (!create_logical_device(ctx)) {
    fprintf(stderr, "ERROR: Could not create logical device\n");
    return false;
  }

  return true;
}

VkInstance lji_gfx_context_get_vk_instance(const lji_gfx_Context *ctx)
{
  return ctx->instance;
}

const char *lji_gfx_context_get_app_name(const lji_gfx_Context *ctx)
{
  return ctx->app_name;
}

void lji_gfx_context_free(lji_gfx_Context *ctx)
{
  free((void*)ctx->app_name);
  vkDestroyDevice(ctx->logical_device, NULL);
  vkDestroyInstance(ctx->instance, NULL);
}

static lji_gfx_Context *create_instance(const char *app_name)
{
  VkApplicationInfo app_info = {
    .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
    .pApplicationName = app_name,
    .apiVersion = VK_API_VERSION_1_3,
  };

  uint32_t instance_extensions_count = 0;
  vkEnumerateInstanceExtensionProperties(NULL, &instance_extensions_count, NULL);
  VkExtensionProperties extension_properties[instance_extensions_count];
  const char *extension_names[instance_extensions_count];
  vkEnumerateInstanceExtensionProperties(NULL, &instance_extensions_count, extension_properties);

  for (size_t i = 0; i < instance_extensions_count; ++i) {
    extension_names[i] = strdup(extension_properties[i].extensionName);
  }

  VkInstanceCreateInfo instance_create_info = {
    .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
    .pApplicationInfo = &app_info,
    .enabledExtensionCount = instance_extensions_count,
    .ppEnabledExtensionNames = extension_names,
#ifdef DEBUG
    .enabledLayerCount = (sizeof(validation_layers)/sizeof(validation_layers[0])),
    .ppEnabledLayerNames = validation_layers,
#endif
  };

  lji_gfx_Context *ctx = malloc(sizeof(struct lji_gfx_Context));
  if(VK_SUCCESS != vkCreateInstance(&instance_create_info, NULL, &ctx->instance)) {
    fprintf(stderr, "ERROR: Could not create Vulkan instance\n");
    free(ctx);
    return NULL;
  }
  ctx->app_name = strdup(app_name);
  return ctx;
}

static bool physical_device_qualifies(VkPhysicalDevice physical_device, VkQueueFlags queue_flags) {
  VkPhysicalDeviceProperties device_properties;
  vkGetPhysicalDeviceProperties(physical_device, &device_properties);
  if (device_properties.apiVersion < VK_MAKE_API_VERSION(0,1,3,0)) {
    return false;
  }

  uint32_t queue_family_count = 0;
  vkGetPhysicalDeviceQueueFamilyProperties(physical_device, &queue_family_count, NULL);

  VkQueueFamilyProperties queue_families[queue_family_count];
  vkGetPhysicalDeviceQueueFamilyProperties(physical_device, &queue_family_count, queue_families);

  VkQueueFlags available_queues = 0;
  for (uint32_t i = 0; i < queue_family_count; ++i) {
    available_queues |= queue_families[i].queueFlags;
  }

  if ((queue_flags & available_queues) != queue_flags) {
    return false;
  }

  return true;
}

static bool select_physical_device(lji_gfx_Context *ctx)
{
  uint32_t device_count;
  vkEnumeratePhysicalDevices(ctx->instance, &device_count, NULL);
  VkPhysicalDevice devices[device_count];
  vkEnumeratePhysicalDevices(ctx->instance, &device_count, devices);

  int qualified_devices_count = 0;
  int qualified_devices[device_count];
  int device_scores[device_count];
  memset(qualified_devices, -1, sizeof(qualified_devices));
  memset(device_scores, 0, sizeof(device_scores));

  for (size_t i = 0; i < device_count; ++i) {
    if (!physical_device_qualifies(devices[i], ctx->requested_queues)) { continue; }
    qualified_devices[i] = 1;
    qualified_devices_count++;
    VkPhysicalDeviceProperties device_properties;
    vkGetPhysicalDeviceProperties(devices[i], &device_properties);
    switch (device_properties.deviceType) {
    case VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU:
      device_scores[i] += 1000;
      break;
    case VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU:
      device_scores[i] += 500;
      break;
    case VK_PHYSICAL_DEVICE_TYPE_VIRTUAL_GPU:
      device_scores[i] += 100;
      break;
    default:
      break;
    }
  }

  if (qualified_devices_count == 0) { return false; }

  int highest_score = 0;
  uint32_t device_index = 0;
  for (size_t i = 0; i < device_count; ++i) {
    if (qualified_devices[i] < 0) { continue; }
    if (device_scores[i] > highest_score) {
      highest_score = device_scores[i];
      device_index = i;
    }
  }

  if (highest_score <= 0) {return false;}

  ctx->physical_device = devices[device_index];
  return true;
}

static bool create_logical_device(lji_gfx_Context *ctx)
{
  uint32_t queue_family_count = 0;
  vkGetPhysicalDeviceQueueFamilyProperties(ctx->physical_device, &queue_family_count, NULL);

  VkQueueFamilyProperties queue_families[queue_family_count];
  vkGetPhysicalDeviceQueueFamilyProperties(ctx->physical_device, &queue_family_count, &queue_families[0]);

  // TODO: Only supporting single graphics queue for now
  uint32_t queue_families_index = 0;
  for(uint32_t i = 0; i < queue_family_count; ++i) {
    if(queue_families[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) {
      queue_families_index = i;
      break;
    }
  }

  ctx->queue_families_index = queue_families_index;
  const float queue_pri = 1.0f;
  VkDeviceQueueCreateInfo queue_create_info = {
    .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
    .queueFamilyIndex = queue_families_index,
    .queueCount = 1,
    .pQueuePriorities = &queue_pri,
  };

  VkPhysicalDeviceVulkan12Features enabled_1_2_features = {
    .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES,
    .descriptorIndexing = true,
    .shaderSampledImageArrayNonUniformIndexing = true,
    .descriptorBindingVariableDescriptorCount = true,
    .runtimeDescriptorArray = true,
    .bufferDeviceAddress = true,
  };

  VkPhysicalDeviceVulkan13Features enabled_1_3_features = {
    .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES,
    .pNext = &enabled_1_2_features,
    .synchronization2 = true,
    .dynamicRendering = true,
  };

  VkPhysicalDeviceFeatures enabled_1_0_features = {
    .samplerAnisotropy = VK_TRUE,
  };

  VkDeviceCreateInfo device_create_info = {
    .sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
    .pNext = &enabled_1_3_features,
    .queueCreateInfoCount = 1,
    .pQueueCreateInfos = &queue_create_info,
    .enabledExtensionCount = (uint32_t) (sizeof(device_extensions) / sizeof(device_extensions[0])),
    .ppEnabledExtensionNames = device_extensions,
    .pEnabledFeatures = &enabled_1_0_features,
  };

  if(VK_SUCCESS != vkCreateDevice(ctx->physical_device, &device_create_info, NULL, &ctx->logical_device)) {
    fprintf(stderr, "ERROR: Could not create logical device\n");
    return false;
  }

  vkGetDeviceQueue(ctx->logical_device, ctx->queue_families_index, 0, &ctx->queue);
  return true;
}

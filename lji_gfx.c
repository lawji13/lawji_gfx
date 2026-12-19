#include "lji_gfx.h"
#include "vk_utils.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_FRAMES_IN_FLIGHT 2

#ifdef _DEBUG
static const char *validation_layers[] = {"VK_LAYER_KHRONOS_validation"};
#endif
static const char *device_extensions[] = {VK_KHR_SWAPCHAIN_EXTENSION_NAME, VK_KHR_SHADER_NON_SEMANTIC_INFO_EXTENSION_NAME};
static const VkFormat image_format = VK_FORMAT_B8G8R8A8_SRGB;

struct lji_gfx_Context {
  const char *app_name;
  VkInstance instance;
  VkSurfaceKHR surface;
  uint32_t window_width;
  uint32_t window_height;
  VkQueueFlags requested_queues;
  VkQueue queue;
  uint32_t queue_families_index;
  VkPhysicalDevice physical_device;
  VkDevice logical_device;
  VkSwapchainKHR swapchain;
  uint32_t swapchain_image_count;
  VkImage *swapchain_images;
  VkImageView *swapchain_image_views;
  VkImage depth_image;
  VkFormat depth_format;
  VkDeviceMemory depth_image_mem;
  VkImageView depth_image_view;
  VkSemaphore img_acquired_semaphores[MAX_FRAMES_IN_FLIGHT];
  VkSemaphore *rendering_complete_semaphores;
  VkFence fences[MAX_FRAMES_IN_FLIGHT];
  VkCommandPool command_pool;
  VkCommandBuffer command_buffers[MAX_FRAMES_IN_FLIGHT];
  uint32_t frame_index;
  uint32_t image_index;
  bool initialized;
#ifdef _DEBUG
  VkDebugUtilsMessengerEXT debug_utils_messenger;
#endif
};

struct lji_gfx_Pipeline {
  VkPipeline pipeline;
  VkPipelineLayout pipeline_layout;
};

struct lji_gfx_Buffer {
  const void *data;
  VkBuffer buffer;
  VkDeviceMemory memory;
  VkBufferUsageFlags usage;
  uint32_t size;
};

static lji_gfx_Context *create_vk_instance(const char *app_name);
static bool select_physical_device(lji_gfx_Context *ctx);
static bool create_logical_device(lji_gfx_Context *ctx);
static bool create_swapchain(lji_gfx_Context *ctx);
static bool create_depth_attachment(lji_gfx_Context *ctx);
static bool create_sync_primitives(lji_gfx_Context *ctx);
static bool allocate_command_buffers(lji_gfx_Context *ctx);
static void create_buffer(lji_gfx_Context *ctx, lji_gfx_Buffer *buffer);
static void copy_buffer(lji_gfx_Context *ctx, VkBuffer dst, VkBuffer src, VkDeviceSize size);
static void recreate_swapchain(lji_gfx_Context *ctx);
static void recreate_depth_attachment(lji_gfx_Context *ctx);
static void transition_image_layout(VkCommandBuffer cb, VkImage image,
                                    VkImageLayout old_layout, VkImageLayout new_layout,
                                    VkPipelineStageFlags2 src_stage, VkAccessFlags2 src_access,
                                    VkPipelineStageFlags2 dst_stage, VkAccessFlags2 dst_access,
                                    VkImageAspectFlagBits aspect_mask);

#ifdef _DEBUG
VKAPI_ATTR VkBool32 VKAPI_CALL debug_utils_messenger_callback(VkDebugUtilsMessageSeverityFlagBitsEXT message_severity,
                                                              VkDebugUtilsMessageTypeFlagsEXT message_type,
                                                              const VkDebugUtilsMessengerCallbackDataEXT *callback_data,
                                                              void *user_data);
#endif
  
lji_gfx_Context *lji_gfx_create_context(const char *app_name)
{
  return create_vk_instance(app_name);
}

bool lji_gfx_context_init(lji_gfx_Context *ctx, VkSurfaceKHR surface, uint32_t window_width, uint32_t window_height, uint32_t requested_queues)
{
  if (VK_NULL_HANDLE == surface) {
    fprintf(stderr, "ERROR: Surface was NULL\n");
    return false;
  }

  ctx->surface = surface;
  ctx->window_width = window_width;
  ctx->window_height = window_height;
  ctx->frame_index = 0;
  
  VkQueueFlags queue_flags = convert_queue_flags(requested_queues);
  ctx->requested_queues = queue_flags | VK_QUEUE_GRAPHICS_BIT;
  
  if (!select_physical_device(ctx)) {
    fprintf(stderr, "ERROR: Could not find suitable GPU device\n");
    return false;
  }

  if (!create_logical_device(ctx)) {
    fprintf(stderr, "ERROR: Could not create logical device\n");
    return false;
  }

  if (!create_swapchain(ctx)) {
    fprintf(stderr, "ERROR: Could not create swapchain\n");
    return false;
  }

  if (!create_depth_attachment(ctx)) {
    fprintf(stderr, "ERROR: Could not create depth attachment\n");
    return false;
  }

  if (!create_sync_primitives(ctx)) {
    fprintf(stderr, "ERROR: Could not create synchronization primitives\n");
    return false;
  }
  
  if (!allocate_command_buffers(ctx)) {
    fprintf(stderr, "ERROR: Could not allocate command buffers\n");
    return false;
  }
  
  ctx->initialized = true;
  return true;
}

lji_gfx_Pipeline *lji_gfx_context_create_pipeline(lji_gfx_Context *ctx, lji_gfx_Pipeline_Create_Info *gfx_pipeline_create_info)
{
  lji_gfx_Pipeline *pipeline = malloc(sizeof(lji_gfx_Pipeline));
  
  VkPipelineLayoutCreateInfo pipeline_layout_create_info = {
    .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
    .setLayoutCount = 0,
  };

  VkPushConstantRange push_constant_range = {0};
  if (gfx_pipeline_create_info->use_push_constant) {
    push_constant_range.stageFlags = VK_SHADER_STAGE_VERTEX_BIT;
    push_constant_range.size = gfx_pipeline_create_info->push_constant_size;
    pipeline_layout_create_info.pushConstantRangeCount = 1;
    pipeline_layout_create_info.pPushConstantRanges = &push_constant_range;
  }
  
  if (VK_SUCCESS != vkCreatePipelineLayout(ctx->logical_device, &pipeline_layout_create_info, NULL, &pipeline->pipeline_layout)) {
    fprintf(stderr, "ERROR: Could not create pipeline layout\n");
    free(pipeline);
    return NULL;
  }

  uint32_t shader_count = gfx_pipeline_create_info->shader_count;
  VkPipelineShaderStageCreateInfo shader_stage_create_info[shader_count] = {};
  VkShaderModule shader_modules[shader_count] = {};

  for (uint32_t i = 0; i < shader_count; ++i) {
    VkShaderModuleCreateInfo module_create_info = {
      .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
      .codeSize = gfx_pipeline_create_info->shader_descs[i].shader_size,
      .pCode = gfx_pipeline_create_info->shader_descs[i].shader_src,
    };

    if(VK_SUCCESS != vkCreateShaderModule(ctx->logical_device, &module_create_info, NULL, &shader_modules[i])) {
      fprintf(stderr, "ERROR: Could not create shader module\n");
      free(pipeline);
      return NULL;
    }
    
    VkShaderStageFlagBits stage = 0;
    switch (gfx_pipeline_create_info->shader_descs[i].type) {
    case VERTEX_SHADER_TYPE:
      stage = VK_SHADER_STAGE_VERTEX_BIT;
      break;
    case FRAGMENT_SHADER_TYPE:
      stage = VK_SHADER_STAGE_FRAGMENT_BIT;
      break;
    default:
      fprintf(stderr, "WARNING: Unsupported shader stage\n");
      continue;
    }
    shader_stage_create_info[i] = (VkPipelineShaderStageCreateInfo) {
      .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
      .stage = stage,
      .module = shader_modules[i],
      .pName = gfx_pipeline_create_info->shader_descs[i].entry_point,
    };
  }
  
  uint32_t vertex_attr_desc_count = gfx_pipeline_create_info->vertex_attr_desc_count;
  VkVertexInputAttributeDescription vertex_attribs_desc[vertex_attr_desc_count] = {};
  for (uint32_t i = 0; i < vertex_attr_desc_count; ++i) {
    VkFormat format;
    switch (gfx_pipeline_create_info->vertex_attr_desc[i].format) {
    case ONE_FLOAT:
      format = VK_FORMAT_R32_SFLOAT;
      break;
    case TWO_FLOATS:
      format = VK_FORMAT_R32G32_SFLOAT;
      break;
    case THREE_FLOATS:
      format = VK_FORMAT_R32G32B32_SFLOAT;
      break;
    default:
      fprintf(stderr, "WARNING: Unsupported vertex format\n");
      continue;
    }
    vertex_attribs_desc[i] = (VkVertexInputAttributeDescription) {
      .binding = gfx_pipeline_create_info->vertex_attr_desc[i].binding,
      .location = gfx_pipeline_create_info->vertex_attr_desc[i].location,
      .offset = gfx_pipeline_create_info->vertex_attr_desc[i].offset,
      .format = format,
    };
  }

  VkVertexInputBindingDescription vertex_binding_desc = {
    .binding = 0,
    .stride = gfx_pipeline_create_info->vertex_stride,
    .inputRate = VK_VERTEX_INPUT_RATE_VERTEX,
  };

  VkPipelineVertexInputStateCreateInfo vertex_input_state_create_info = {
    .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,
    .vertexBindingDescriptionCount = 1,
    .pVertexBindingDescriptions = &vertex_binding_desc,
    .vertexAttributeDescriptionCount = gfx_pipeline_create_info->vertex_attr_desc_count,
    .pVertexAttributeDescriptions = vertex_attribs_desc,
  };

  VkPipelineInputAssemblyStateCreateInfo pipeline_input_assembly_state_create_info = {
    .sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
    .topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,
  };

  VkDynamicState dynamic_states[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};  
  VkPipelineDynamicStateCreateInfo dynamic_state_create_info = {
    .sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO,
    .dynamicStateCount = 2,
    .pDynamicStates = dynamic_states,
  };

  VkPipelineViewportStateCreateInfo viewport_state_create_info = {
    .sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
    .viewportCount = 1,
    .scissorCount = 1
  };
    
  VkPipelineRasterizationStateCreateInfo rasterization_state_create_info = {
    .sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
    .lineWidth = 1.0f,
  };

  VkPipelineMultisampleStateCreateInfo multisample_state_create_info = {
    .sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
    .rasterizationSamples = VK_SAMPLE_COUNT_1_BIT,
  };

  VkPipelineDepthStencilStateCreateInfo depth_stencil_state = {
    .sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO,
    .depthTestEnable = VK_TRUE,
    .depthWriteEnable = VK_TRUE,
    .depthCompareOp = VK_COMPARE_OP_LESS_OR_EQUAL,
  };

  VkPipelineColorBlendAttachmentState blend_attachment_state = {
    .colorWriteMask = 0xF,
  };
    
  VkPipelineColorBlendStateCreateInfo color_blend_state_create_info = {
    .sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
    .attachmentCount = 1,
    .pAttachments = &blend_attachment_state,
  };

  VkPipelineRenderingCreateInfo rendering_create_info = {
    .sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO,
    .colorAttachmentCount = 1,
    .pColorAttachmentFormats = &image_format,
    .depthAttachmentFormat = ctx->depth_format,
  };

  VkGraphicsPipelineCreateInfo pipeline_create_info = {
    .sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
    .pNext = &rendering_create_info,
    .stageCount = 2,
    .pStages = shader_stage_create_info,
    .pVertexInputState = &vertex_input_state_create_info,
    .pInputAssemblyState = &pipeline_input_assembly_state_create_info,
    .pViewportState = &viewport_state_create_info,
    .pRasterizationState = &rasterization_state_create_info,
    .pMultisampleState = &multisample_state_create_info,
    .pDepthStencilState = &depth_stencil_state,
    .pColorBlendState = &color_blend_state_create_info,
    .layout = pipeline->pipeline_layout,
    .pDynamicState = &dynamic_state_create_info,
  };
  
  if(VK_SUCCESS != vkCreateGraphicsPipelines(ctx->logical_device, NULL, 1, &pipeline_create_info, NULL, &pipeline->pipeline)) {
    fprintf(stderr, "ERROR: Could not create graphics pipeline\n");
    free(pipeline);
    return NULL;
  }

  for (uint32_t i = 0; i < shader_count; ++i) {
    vkDestroyShaderModule(ctx->logical_device, shader_modules[i], NULL);
  }
  return pipeline;
}

void lji_gfx_context_free_pipeline(lji_gfx_Context *ctx, lji_gfx_Pipeline *pipeline)
{
  vkDestroyPipeline(ctx->logical_device, pipeline->pipeline, NULL);
  vkDestroyPipelineLayout(ctx->logical_device, pipeline->pipeline_layout, NULL);
  free(pipeline);
}

lji_gfx_Buffer *lji_gfx_context_create_buffer(lji_gfx_Context *ctx, const void *data, const uint32_t size, const uint32_t usage_flags)
{
  lji_gfx_Buffer *buffer = malloc(sizeof(lji_gfx_Buffer));
  
  VkBufferUsageFlags vk_usage_flags = convert_buffer_flags(usage_flags);
  if (usage_flags & VERTEX_BUFFER_TYPE || usage_flags & INDEX_BUFFER_TYPE) {
    vk_usage_flags |= VK_BUFFER_USAGE_TRANSFER_DST_BIT;
  }

  buffer->data = data;
  buffer->size = size;
  buffer->usage = vk_usage_flags;
  create_buffer(ctx, buffer);
  return buffer;

  // TODO:
  /* if (usage_flags & SHADER_DEVICE_ADDRESS) { */
  /*   return NULL; // TODO */
  /* } */

  /* return NULL; */
}

bool lji_gfx_context_upload_buffer(lji_gfx_Context *ctx, lji_gfx_Buffer *buffer)
{
  lji_gfx_Buffer *staging_buffer = malloc(sizeof(lji_gfx_Buffer));
  staging_buffer->usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
  staging_buffer->size = buffer->size;
  create_buffer(ctx, staging_buffer);

  void* data;
  vkMapMemory(ctx->logical_device, staging_buffer->memory, 0, staging_buffer->size, 0, &data);
  memcpy(data, buffer->data, buffer->size);
  vkUnmapMemory(ctx->logical_device, staging_buffer->memory);

  copy_buffer(ctx, buffer->buffer, staging_buffer->buffer, staging_buffer->size);

  lji_gfx_context_free_buffer(ctx, staging_buffer);
  return true;
}

void lji_gfx_context_free_buffer(lji_gfx_Context *ctx, lji_gfx_Buffer *buffer)
{
  vkDestroyBuffer(ctx->logical_device, buffer->buffer, NULL); 
  vkFreeMemory(ctx->logical_device, buffer->memory, NULL);
  free(buffer);
}

void lji_gfx_context_push_constant(lji_gfx_Context *ctx, lji_gfx_Pipeline *pipeline, const void *data, uint32_t size)
{
  vkCmdPushConstants(ctx->command_buffers[ctx->frame_index], pipeline->pipeline_layout, VK_SHADER_STAGE_VERTEX_BIT, 0, size, data);
}

void lji_gfx_context_begin_frame(lji_gfx_Context *ctx)
{
  vkWaitForFences(ctx->logical_device, 1, &ctx->fences[ctx->frame_index], VK_TRUE, UINT64_MAX);

  VkResult res;
  if(VK_SUCCESS != (res = vkAcquireNextImageKHR(ctx->logical_device, ctx->swapchain, UINT64_MAX, ctx->img_acquired_semaphores[ctx->frame_index], NULL, &ctx->image_index))) {
    if(res == VK_ERROR_OUT_OF_DATE_KHR || VK_SUBOPTIMAL_KHR) {
      recreate_swapchain(ctx);
      recreate_depth_attachment(ctx);
    }

    vkResetFences(ctx->logical_device, 1, &ctx->fences[ctx->frame_index]);
    return;
  }
  
  vkResetFences(ctx->logical_device, 1, &ctx->fences[ctx->frame_index]);
}

void lji_gfx_context_begin_command(lji_gfx_Context *ctx)
{
  VkCommandBuffer cb = ctx->command_buffers[ctx->frame_index];

  if (VK_SUCCESS != vkResetCommandBuffer(cb, 0)) {
    fprintf(stderr, "WARNING: Could not reset command buffer\n");
    return;
  }

  VkCommandBufferBeginInfo command_buffer_begin_info = {
    .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
    .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT,
  };

  if (VK_SUCCESS != vkBeginCommandBuffer(cb, &command_buffer_begin_info)) {
    fprintf(stderr, "WARNING: Could not begin command buffer\n");
    return;
  }

  transition_image_layout(cb, ctx->swapchain_images[ctx->image_index],
                          VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_ATTACHMENT_OPTIMAL,
                          VK_PIPELINE_STAGE_2_TOP_OF_PIPE_BIT, 0,
                          VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
                          VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,
                          VK_IMAGE_ASPECT_COLOR_BIT);

  transition_image_layout(cb, ctx->depth_image,
                          VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_ATTACHMENT_OPTIMAL,
                          VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT,
                          VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
                          VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT,
                          VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
                          VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT
                         );

  VkRenderingAttachmentInfo color_attachment_info = {
    .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
    .imageView = ctx->swapchain_image_views[ctx->image_index],
    .imageLayout = VK_IMAGE_LAYOUT_ATTACHMENT_OPTIMAL,
    .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
    .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
    .clearValue = {
      .color = {{ 0.0f, 0.0f, 0.0f, 1.0f }},
    },
  };

  VkRenderingAttachmentInfo depth_attachment_info = {
    .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
    .imageView = ctx->depth_image_view,
    .imageLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL,
    .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
    .storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
    .clearValue = { .depthStencil = { 1.0f, 0 } },
  };

  VkRenderingInfo rendering_info = {
    .sType = VK_STRUCTURE_TYPE_RENDERING_INFO,
    .renderArea = {
      .extent = {.width = ctx->window_width, .height = ctx->window_height}
    },
    .layerCount = 1,
    .colorAttachmentCount = 1,
    .pColorAttachments = &color_attachment_info,
    .pDepthAttachment = &depth_attachment_info,
  };

  vkCmdBeginRendering(cb, &rendering_info);
}

void lji_gfx_context_bind_pipeline(lji_gfx_Context *ctx, lji_gfx_Pipeline *pipeline)
{
  VkCommandBuffer cb = ctx->command_buffers[ctx->frame_index];
    
  vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline->pipeline);
  
  VkViewport viewport = {
    .width = (float) ctx->window_width,
    .height = (float) ctx->window_height,
    .minDepth = 0.0f,
    .maxDepth = 1.0f,
  };
  
  VkRect2D scissor = {
    .extent = {
      .width = ctx->window_width,
      .height = ctx->window_height
    },
  };

  vkCmdSetViewport(cb, 0, 1, &viewport);
  vkCmdSetScissor(cb, 0, 1, &scissor);
}

void lji_gfx_context_bind_buffer(lji_gfx_Context *ctx, lji_gfx_Buffer *buffer)
{
  VkCommandBuffer cb = ctx->command_buffers[ctx->frame_index];

  if (VK_BUFFER_USAGE_VERTEX_BUFFER_BIT & buffer->usage) {
    VkDeviceSize offsets[] = {0};
    vkCmdBindVertexBuffers(cb, 0, 1, &buffer->buffer, offsets);
  }
  else if(VK_BUFFER_USAGE_INDEX_BUFFER_BIT & buffer->usage) {
    vkCmdBindIndexBuffer(cb, buffer->buffer, 0, VK_INDEX_TYPE_UINT32);
  }
}

void lji_gfx_context_draw(lji_gfx_Context *ctx, const uint32_t vertex_count, const  uint32_t instance_count, const uint32_t first_vertex, const uint32_t first_instance)
{
  vkCmdDraw(ctx->command_buffers[ctx->frame_index], vertex_count, instance_count, first_vertex, first_instance);
}

void lji_gfx_context_end_command(lji_gfx_Context *ctx)
{
  VkCommandBuffer cb = ctx->command_buffers[ctx->frame_index];
  vkCmdEndRendering(cb);
  
  transition_image_layout(cb, ctx->swapchain_images[ctx->image_index],
                          VK_IMAGE_LAYOUT_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,
                          VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
                          VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,
                          VK_PIPELINE_STAGE_2_BOTTOM_OF_PIPE_BIT, 0,
                          VK_IMAGE_ASPECT_COLOR_BIT);

  if (VK_SUCCESS != vkEndCommandBuffer(cb)) {
    fprintf(stderr, "WARNING: Could not end command buffer\n");
  }

  VkPipelineStageFlags wait_stage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
  VkSubmitInfo submit_info = {
    .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
    .waitSemaphoreCount = 1,
    .pWaitSemaphores = &ctx->img_acquired_semaphores[ctx->frame_index],
    .pWaitDstStageMask = &wait_stage,
    .commandBufferCount = 1,
    .pCommandBuffers = &cb,
    .signalSemaphoreCount = 1,
    .pSignalSemaphores = &ctx->rendering_complete_semaphores[ctx->image_index],
  };

  if (VK_SUCCESS != vkQueueSubmit(ctx->queue, 1, &submit_info, ctx->fences[ctx->frame_index])) {
    fprintf(stderr, "WARNING: Could not submit draw command to queue\n");
  }
}

void lji_gfx_context_end_frame(lji_gfx_Context *ctx)
{
  VkPresentInfoKHR present_info = {
    .sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR,
    .waitSemaphoreCount = 1,
    .pWaitSemaphores = &ctx->rendering_complete_semaphores[ctx->image_index],
    .swapchainCount = 1,
    .pSwapchains = &ctx->swapchain,
    .pImageIndices = &ctx->image_index
  };

  VkResult res;
  if (VK_SUCCESS != (res = vkQueuePresentKHR(ctx->queue, &present_info))) {
    if(res == VK_ERROR_OUT_OF_DATE_KHR || res == VK_SUBOPTIMAL_KHR) {
      return;
    }
  }
  ctx->frame_index = (ctx->frame_index + 1) % MAX_FRAMES_IN_FLIGHT;
  vkDeviceWaitIdle(ctx->logical_device);
}

void lji_gfx_context_set_window_size(lji_gfx_Context *ctx, const uint32_t width, const uint32_t height)
{
  ctx->window_width = width;
  ctx->window_height = height;
  if (ctx->initialized && ctx->swapchain != VK_NULL_HANDLE) {
    recreate_swapchain(ctx);
    recreate_depth_attachment(ctx);
  }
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
  vkDeviceWaitIdle(ctx->logical_device);
  free((void*)ctx->app_name);
  vkDestroyCommandPool(ctx->logical_device, ctx->command_pool, NULL);
  for(uint32_t i = 0; i < MAX_FRAMES_IN_FLIGHT; ++i) {
    vkDestroySemaphore(ctx->logical_device, ctx->img_acquired_semaphores[i], NULL);
    vkDestroyFence(ctx->logical_device, ctx->fences[i], NULL);
  }
  for(uint32_t i = 0; i < ctx->swapchain_image_count; ++i) {
    vkDestroySemaphore(ctx->logical_device, ctx->rendering_complete_semaphores[i], NULL);
  }
  free(ctx->rendering_complete_semaphores);
  vkDestroyImageView(ctx->logical_device, ctx->depth_image_view, NULL);
  vkDestroyImage(ctx->logical_device, ctx->depth_image, NULL);
  vkFreeMemory(ctx->logical_device, ctx->depth_image_mem, NULL);
  for (uint32_t i = 0; i < ctx->swapchain_image_count; ++i) {
    vkDestroyImageView(ctx->logical_device, ctx->swapchain_image_views[i], NULL);
  }
  free(ctx->swapchain_image_views);
  free(ctx->swapchain_images);
  vkDestroySwapchainKHR(ctx->logical_device, ctx->swapchain, NULL);
  vkDestroyDevice(ctx->logical_device, NULL);
  vkDestroySurfaceKHR(ctx->instance, ctx->surface, NULL);
#ifdef _DEBUG
  if (VK_NULL_HANDLE != ctx->debug_utils_messenger) {
    PFN_vkDestroyDebugUtilsMessengerEXT destroy_debug_utils_messenger = (PFN_vkDestroyDebugUtilsMessengerEXT)
      vkGetInstanceProcAddr(ctx->instance, "vkDestroyDebugUtilsMessengerEXT");

    if (NULL != destroy_debug_utils_messenger) {
      destroy_debug_utils_messenger(ctx->instance, ctx->debug_utils_messenger, NULL);
    }
  }
#endif
  vkDestroyInstance(ctx->instance, NULL);
  free(ctx);
}

static lji_gfx_Context *create_vk_instance(const char *app_name)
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

#ifdef _DEBUG
  bool debug_extension = false;
#endif
  
  for (size_t i = 0; i < instance_extensions_count; ++i) {
    extension_names[i] = extension_properties[i].extensionName;
#ifdef _DEBUG
    if (0 == strcmp(extension_names[i], VK_EXT_DEBUG_UTILS_EXTENSION_NAME)) { debug_extension = true; }
#endif
  }

#ifdef _DEBUG
  VkDebugUtilsMessengerCreateInfoEXT debug_utils_create_info = {0};
  if (debug_extension) {
    debug_utils_create_info.sType =VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT;
    debug_utils_create_info.pNext = NULL;
    debug_utils_create_info.messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT;
    debug_utils_create_info.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT;
    debug_utils_create_info.pfnUserCallback = debug_utils_messenger_callback;
  }

#endif
 
  VkInstanceCreateInfo instance_create_info = {
    .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
    .pApplicationInfo = &app_info,
    .enabledExtensionCount = instance_extensions_count,
    .ppEnabledExtensionNames = extension_names,
#ifdef _DEBUG
    .enabledLayerCount = (sizeof(validation_layers)/sizeof(validation_layers[0])),
    .ppEnabledLayerNames = validation_layers,
#endif
  };
  
#ifdef _DEBUG
  if (debug_extension) {
    instance_create_info.pNext = &debug_utils_create_info;
  }
#endif

  lji_gfx_Context *ctx = malloc(sizeof(struct lji_gfx_Context));
  if(VK_SUCCESS != vkCreateInstance(&instance_create_info, NULL, &ctx->instance)) {
    fprintf(stderr, "ERROR: Could not create Vulkan instance\n");
    free(ctx);
    return NULL;
  }

#ifdef _DEBUG
  PFN_vkCreateDebugUtilsMessengerEXT create_debug_utils_messenger = (PFN_vkCreateDebugUtilsMessengerEXT)
    vkGetInstanceProcAddr(ctx->instance, "vkCreateDebugUtilsMessengerEXT");

  if (NULL != create_debug_utils_messenger) {
    if (VK_SUCCESS != create_debug_utils_messenger(ctx->instance, &debug_utils_create_info, NULL, &ctx->debug_utils_messenger)) {
      fprintf(stderr, "WARNING: Could not add debug message callback\n");
      ctx->debug_utils_messenger = VK_NULL_HANDLE;
    }
  }
#endif

  ctx->app_name = strdup(app_name);
  ctx->initialized = false;
  return ctx;
}

static bool physical_device_qualifies(VkPhysicalDevice physical_device, VkQueueFlags queue_flags)
{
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
      VkBool32 present_support = VK_FALSE;
      vkGetPhysicalDeviceSurfaceSupportKHR(ctx->physical_device, i, ctx->surface, &present_support);
      if (VK_TRUE == present_support) {
        break;
      }
    }
  }

  ctx->queue_families_index = queue_families_index;
  const float queue_pri[] = {1.0f};
  VkDeviceQueueCreateInfo queue_create_info = {
    .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
    .queueFamilyIndex = queue_families_index,
    .queueCount = 1,
    .pQueuePriorities = queue_pri,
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

static bool create_swapchain(lji_gfx_Context *ctx)
{
  VkSurfaceCapabilitiesKHR surface_capabilities = {0};
  vkGetPhysicalDeviceSurfaceCapabilitiesKHR(ctx->physical_device, ctx->surface, &surface_capabilities);

  VkExtent2D extent = surface_capabilities.currentExtent;
  if(surface_capabilities.currentExtent.width == 0xFFFFFFFF) {
    extent = (VkExtent2D) {
      .width = ctx->window_width,
      .height = ctx->window_height,
    };
  }

  VkSwapchainCreateInfoKHR swapchain_create_info = {
    .sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR,
    .surface = ctx->surface,
    .minImageCount = surface_capabilities.minImageCount,
    .imageFormat = image_format,
    .imageColorSpace = VK_COLORSPACE_SRGB_NONLINEAR_KHR,
    .imageExtent = extent,
    .imageArrayLayers = 1,
    .imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT,
    .preTransform = VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR,
    .compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR,
    .presentMode = VK_PRESENT_MODE_FIFO_KHR,
    /* .presentMode = VK_PRESENT_MODE_IMMEDIATE_KHR, */
  };

  if(VK_SUCCESS != vkCreateSwapchainKHR(ctx->logical_device, &swapchain_create_info, NULL, &ctx->swapchain)) {
    fprintf(stderr, "ERROR: Could not create Swapchain\n");
    return false;
  }

  vkGetSwapchainImagesKHR(ctx->logical_device, ctx->swapchain, &ctx->swapchain_image_count, NULL);
  ctx->swapchain_images = malloc(sizeof(VkImage) * ctx->swapchain_image_count);
  vkGetSwapchainImagesKHR(ctx->logical_device, ctx->swapchain, &ctx->swapchain_image_count, ctx->swapchain_images);

  ctx->swapchain_image_views = malloc(sizeof(VkImageView) * ctx->swapchain_image_count);

  for(uint32_t i = 0; i < ctx->swapchain_image_count; ++i) {
    VkImageViewCreateInfo image_views_create_info = {
      .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
      .image = ctx->swapchain_images[i],
      .viewType = VK_IMAGE_VIEW_TYPE_2D,
      .format = image_format,
      .subresourceRange = {
        .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
        .levelCount = 1,
        .layerCount = 1
      },
    };
    
    if(VK_SUCCESS != vkCreateImageView(ctx->logical_device, &image_views_create_info, NULL, &ctx->swapchain_image_views[i])) {
      fprintf(stderr, "ERROR: Could not create swapchain image view[%u]\n", i);
      return false;
    }
  }

  return true;
}

static bool create_depth_attachment(lji_gfx_Context *ctx)
{
  VkFormat depth_format_list[] = {VK_FORMAT_D32_SFLOAT_S8_UINT, VK_FORMAT_D24_UNORM_S8_UINT};
  for(size_t i = 0; i < 2; ++i) {
    VkFormatProperties2 format_properties = {
      .sType = VK_STRUCTURE_TYPE_FORMAT_PROPERTIES_2,
    };
    
    vkGetPhysicalDeviceFormatProperties2(ctx->physical_device, depth_format_list[i], &format_properties);
    if (format_properties.formatProperties.optimalTilingFeatures & VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT) {
      ctx->depth_format = depth_format_list[i];
      break;
    }
  }

  VkImageCreateInfo depth_image_create_info = {
    .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
    .imageType = VK_IMAGE_TYPE_2D,
    .format = ctx->depth_format,
    .extent = {
      .width = ctx->window_width,
      .height = ctx->window_height,
      .depth = 1,
    },
    .mipLevels = 1,
    .arrayLayers = 1,
    .samples = VK_SAMPLE_COUNT_1_BIT,
    .tiling = VK_IMAGE_TILING_OPTIMAL,
    .usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,
    .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
  };

  if(VK_SUCCESS != vkCreateImage(ctx->logical_device, &depth_image_create_info, NULL, &ctx->depth_image)) {
    fprintf(stderr, "ERROR: Could not create depth image\n");
    return false;
  }

  VkMemoryRequirements mem_reqs;
  vkGetImageMemoryRequirements(ctx->logical_device, ctx->depth_image, &mem_reqs);

  VkMemoryAllocateInfo alloc_info = {
    .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
    .allocationSize = mem_reqs.size,
    .memoryTypeIndex = find_memory(&ctx->physical_device, mem_reqs.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT),
  };

  if(VK_SUCCESS != vkAllocateMemory(ctx->logical_device, &alloc_info, NULL, &ctx->depth_image_mem)) {
    fprintf(stderr, "ERROR: Could not allocate depth image memory\n");
    return false;
  }

  vkBindImageMemory(ctx->logical_device, ctx->depth_image, ctx->depth_image_mem, 0);

  VkImageViewCreateInfo view_create_info = {
    .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
    .image = ctx->depth_image,
    .viewType = VK_IMAGE_VIEW_TYPE_2D,
    .format = ctx->depth_format,
    .subresourceRange = {
      .aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT,
      .levelCount = 1,
      .layerCount = 1,
    },
  };

  if(VK_SUCCESS != vkCreateImageView(ctx->logical_device, &view_create_info, NULL, &ctx->depth_image_view)) {
    fprintf(stderr, "ERROR: Could not create depth image view\n");
    return false;
  }

  return true;
}

static bool create_sync_primitives(lji_gfx_Context *ctx)
{
  VkSemaphoreCreateInfo semaphore_create_info = {
    .sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO,
  };
  
  VkFenceCreateInfo fence_create_info = {
    .sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO,
    .flags = VK_FENCE_CREATE_SIGNALED_BIT,
  };

  for(uint32_t i = 0; i < MAX_FRAMES_IN_FLIGHT; ++i) {
    if(VK_SUCCESS != vkCreateSemaphore(ctx->logical_device, &semaphore_create_info, NULL, &ctx->img_acquired_semaphores[i]) ||
       VK_SUCCESS != vkCreateFence(ctx->logical_device, &fence_create_info, NULL, &ctx->fences[i])) {
      fprintf(stderr, "ERROR: Could not create sync objects for frame %u\n", i);
      return false;
    }
  }

  ctx->rendering_complete_semaphores = malloc(sizeof(VkSemaphore) * ctx->swapchain_image_count);
  for(uint32_t i = 0; i < ctx->swapchain_image_count; ++i) {
    if(VK_SUCCESS != vkCreateSemaphore(ctx->logical_device, &semaphore_create_info, NULL, &ctx->rendering_complete_semaphores[i])) {
      fprintf(stderr, "ERROR: Could not create sync objects for image %u\n", i);
      free(ctx->rendering_complete_semaphores);
      return false;
    }
  }

  return true;
}

static bool allocate_command_buffers(lji_gfx_Context *ctx)
{
  VkCommandPoolCreateInfo command_pool_create_info = {
    .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
    .flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT,
    .queueFamilyIndex = ctx->queue_families_index,
  };

  if(VK_SUCCESS != vkCreateCommandPool(ctx->logical_device, &command_pool_create_info, NULL, &ctx->command_pool)) {
    fprintf(stderr, "ERROR: Could not create command pool\n");
    return false;
  }

  VkCommandBufferAllocateInfo command_buffer_alloc_info = {
    .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
    .commandPool = ctx->command_pool,
    .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
    .commandBufferCount = MAX_FRAMES_IN_FLIGHT,
  };

  if(VK_SUCCESS != vkAllocateCommandBuffers(ctx->logical_device, &command_buffer_alloc_info, ctx->command_buffers)) {
    fprintf(stderr, "ERROR: Could not allocate command buffers\n");
    return false;
  }
  
  return true;
}

static void create_buffer(lji_gfx_Context *ctx, lji_gfx_Buffer *buffer)
{
  VkBufferCreateInfo buffer_create_info = {
    .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
    .size = buffer->size,
    .usage = buffer->usage,
  };

  if (VK_SUCCESS != vkCreateBuffer(ctx->logical_device, &buffer_create_info, NULL, &buffer->buffer)) {
    fprintf(stderr, "ERROR: Failed to create buffer\n");
    free(buffer);
    buffer = NULL;
    return;
  }
  
  VkMemoryRequirements mem_reqs;
  vkGetBufferMemoryRequirements(ctx->logical_device, buffer->buffer, &mem_reqs);

  VkMemoryPropertyFlagBits mem_flags = 0;
  if (buffer->usage & VK_BUFFER_USAGE_VERTEX_BUFFER_BIT || buffer->usage & VK_BUFFER_USAGE_INDEX_BUFFER_BIT) {
    mem_flags |= VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
  }
  else {
    mem_flags |= VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
  }

  VkMemoryAllocateInfo alloc_info = {
    .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
    .allocationSize = mem_reqs.size,
    .memoryTypeIndex = find_memory(&ctx->physical_device, mem_reqs.memoryTypeBits, mem_flags),
  };

  if (VK_SUCCESS != vkAllocateMemory(ctx->logical_device, &alloc_info, NULL, &buffer->memory)) {
    fprintf(stderr, "ERROR: Failed to allocate buffer memory\n");
    vkDestroyBuffer(ctx->logical_device, buffer->buffer, NULL); 
    free(buffer);
    buffer = NULL;
    return;
  }
  
  vkBindBufferMemory(ctx->logical_device, buffer->buffer, buffer->memory, 0);

  return;
}

static void copy_buffer(lji_gfx_Context *ctx, VkBuffer dst, VkBuffer src, VkDeviceSize size)
{
  VkCommandBufferAllocateInfo alloc_info = {
    .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
    .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
    .commandPool = ctx->command_pool,
    .commandBufferCount = 1,
  };

  VkCommandBuffer command_buffer;
  vkAllocateCommandBuffers(ctx->logical_device, &alloc_info, &command_buffer);

  VkCommandBufferBeginInfo begin_info = {
    .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
    .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT,
  };

  vkBeginCommandBuffer(command_buffer, &begin_info);

  VkBufferCopy copy_region = {
    .size = size,
  };
  
  vkCmdCopyBuffer(command_buffer, src, dst, 1, &copy_region);
  vkEndCommandBuffer(command_buffer);

  VkSubmitInfo submit_info = {
    .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
    .commandBufferCount = 1,
    .pCommandBuffers = &command_buffer,
  };
  
  vkQueueSubmit(ctx->queue, 1, &submit_info, VK_NULL_HANDLE);
  vkQueueWaitIdle(ctx->queue);

  vkFreeCommandBuffers(ctx->logical_device, ctx->command_pool, 1, &command_buffer);
}

static void recreate_swapchain(lji_gfx_Context *ctx)
{
  vkDeviceWaitIdle(ctx->logical_device);
  if (ctx->rendering_complete_semaphores) {
    for(uint32_t i = 0; i < ctx->swapchain_image_count; ++i) {
      vkDestroySemaphore(ctx->logical_device, ctx->rendering_complete_semaphores[i], NULL);
    }
    free(ctx->rendering_complete_semaphores);
    ctx->rendering_complete_semaphores = NULL;
  }
  if (ctx->swapchain_image_views) {
    for(uint32_t i = 0; i < ctx->swapchain_image_count; ++i) {
      vkDestroyImageView(ctx->logical_device, ctx->swapchain_image_views[i], NULL);
    }
    free(ctx->swapchain_image_views);
    ctx->swapchain_image_views = NULL;
  }
  free(ctx->swapchain_images);
  ctx->swapchain_images = NULL;
  vkDestroySwapchainKHR(ctx->logical_device, ctx->swapchain, NULL);

  create_swapchain(ctx);

  VkSemaphoreCreateInfo semaphore_create_info = {
    .sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO,
  };
  
  ctx->rendering_complete_semaphores = malloc(sizeof(VkSemaphore) * ctx->swapchain_image_count);
  for(uint32_t i = 0; i < ctx->swapchain_image_count; ++i) {
    vkCreateSemaphore(ctx->logical_device, &semaphore_create_info, NULL, &ctx->rendering_complete_semaphores[i]);
  }
}

static void recreate_depth_attachment(lji_gfx_Context *ctx)
{
  vkDeviceWaitIdle(ctx->logical_device);
  for(uint32_t i = 0; i < MAX_FRAMES_IN_FLIGHT; ++i) {
    vkDestroySemaphore(ctx->logical_device, ctx->img_acquired_semaphores[i], NULL);
  }

  VkSemaphoreCreateInfo semaphore_create_info = { .sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO };

  for(uint32_t i = 0; i < MAX_FRAMES_IN_FLIGHT; ++i) {
    vkCreateSemaphore(ctx->logical_device, &semaphore_create_info, NULL, &ctx->img_acquired_semaphores[i]);
  }
    
  vkDestroyImageView(ctx->logical_device, ctx->depth_image_view, NULL);
  vkDestroyImage(ctx->logical_device, ctx->depth_image, NULL);
  vkFreeMemory(ctx->logical_device, ctx->depth_image_mem, NULL);
  create_depth_attachment(ctx);
}

static void transition_image_layout(VkCommandBuffer cb, VkImage image,
                                    VkImageLayout old_layout, VkImageLayout new_layout,
                                    VkPipelineStageFlags2 src_stage, VkAccessFlags2 src_access,
                                    VkPipelineStageFlags2 dst_stage, VkAccessFlags2 dst_access,
                                    VkImageAspectFlagBits aspect_mask)
{
  VkImageMemoryBarrier2 barrier = {
    .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
    .srcStageMask = src_stage,
    .srcAccessMask = src_access,
    .dstStageMask = dst_stage,
    .dstAccessMask = dst_access,
    .oldLayout = old_layout,
    .newLayout = new_layout,
    .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
    .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
    .image = image,
    .subresourceRange = {
      .aspectMask = aspect_mask,
      .levelCount = 1,
      .layerCount = 1,
    },
  };

  VkDependencyInfo dependency_info = {
    .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
    .imageMemoryBarrierCount = 1,
    .pImageMemoryBarriers = &barrier,
  };

  vkCmdPipelineBarrier2(cb, &dependency_info);
  
}

#ifdef _DEBUG
VKAPI_ATTR VkBool32 VKAPI_CALL debug_utils_messenger_callback(
                                                              VkDebugUtilsMessageSeverityFlagBitsEXT message_severity,
                                                              VkDebugUtilsMessageTypeFlagsEXT,
                                                              const VkDebugUtilsMessengerCallbackDataEXT *callback_data,
                                                              void *)
{
	if (message_severity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT) {
    fprintf(stderr, "WARNING: %s: %d, %s, %s", __func__, callback_data->messageIdNumber, callback_data->pMessageIdName, callback_data->pMessage);
	}
	else if (message_severity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT) {
    fprintf(stderr, "ERROR: %s: %d, %s, %s", __func__, callback_data->messageIdNumber, callback_data->pMessageIdName, callback_data->pMessage);
	}
	return VK_FALSE;
}
#endif

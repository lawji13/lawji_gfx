#ifndef LJI_GFX_H
#define LJI_GFX_H

#include <vulkan/vulkan.h>
#include <stdint.h>

#ifdef LJI_GFX_MAX_FRAMES_IN_FLIGHT
#define MAX_FRAMES_IN_FLIGHT LJI_GFX_MAX_FRAMES_IN_FLIGHT
#else
#define MAX_FRAMES_IN_FLIGHT 2
#endif

#ifndef LJI_NO_STRIP
#define gfx_Context lji_gfx_Context
#define gfx_Pipeline lji_gfx_Pipeline
#define gfx_Buffer lji_gfx_Buffer
#define gfx_Pipeline_Create_Info lji_gfx_Pipeline_Create_Info
#define gfx_Vertex_Attribute_Desc lji_gfx_Vertex_Attribute_Desc
#define gfx_Shader_Desc lji_gfx_Shader_Desc
#define gfx_Queue_Type lji_gfx_Queue_Type
#define gfx_Buffer_Usage_Type lji_gfx_Buffer_Usage_Type
#define gfx_Vertex_Attribute_Format lji_gfx_Vertex_Attribute_Format
#define gfx_create_context lji_gfx_create_context
#define gfx_context_init lji_gfx_context_init
#define gfx_context_begin_frame lji_gfx_context_begin_frame
#define gfx_context_end_frame lji_gfx_context_end_frame
#define gfx_context_begin_command lji_gfx_context_begin_command
#define gfx_context_end_command lji_gfx_context_end_command
#define gfx_context_draw lji_gfx_context_draw
#define gfx_context_create_pipeline lji_gfx_context_create_pipeline
#define gfx_context_bind_pipeline lji_gfx_context_bind_pipeline
#define gfx_context_free_pipeline lji_gfx_context_free_pipeline
#define gfx_context_create_buffer lji_gfx_context_create_buffer
#define gfx_context_upload_buffer lji_gfx_context_upload_buffer
#define gfx_context_bind_buffer lji_gfx_context_bind_buffer
#define gfx_context_free_buffer lji_gfx_context_free_buffer
#define gfx_context_push_constant lji_gfx_context_push_constant
#define gfx_context_set_window_size lji_gfx_context_set_window_size
#define gfx_context_get_vk_instance lji_gfx_context_get_vk_instance
#define gfx_context_get_app_name lji_gfx_context_get_app_name
#define gfx_context_free lji_gfx_context_free
#endif

enum lji_gfx_Queue_Type {
  GRAPHICS_QUEUE = 1u << 0,
  COMPUTE_QUEUE  = 1u << 1,
  TRANSFER_QUEUE = 1u << 2,
};

enum lji_gfx_Buffer_Usage_Type {
  VERTEX_BUFFER_TYPE    = 1u << 1,
  INDEX_BUFFER_TYPE     = 1u << 2,
  SHADER_DEVICE_ADDRESS = 1u << 3,
};

enum lji_gfx_Shader_Type {
  VERTEX_SHADER_TYPE,
  FRAGMENT_SHADER_TYPE,
  NUM_SHADER_TYPES,
};

enum lji_gfx_Vertex_Attribute_Format {
  ONE_FLOAT,
  TWO_FLOATS,
  THREE_FLOATS,
  NUM_VERTEX_ATTR_FORMATS,
};

typedef struct lji_gfx_Vertex_Attribute_Desc {
  const uint32_t binding;
  const uint32_t location;
  const enum lji_gfx_Vertex_Attribute_Format format;
  const uint32_t offset;
}lji_gfx_Vertex_Attribute_Desc;

typedef struct lji_gfx_Shader_Desc {
  const enum lji_gfx_Shader_Type type;
  const char *entry_point;
  const uint32_t *shader_src;
  const uint32_t shader_size;
  
}lji_gfx_Shader_Desc;

typedef struct lji_gfx_Pipeline_Create_Info {
  const lji_gfx_Shader_Desc *shader_descs;
  const uint32_t shader_count;
  const size_t vertex_stride;
  const lji_gfx_Vertex_Attribute_Desc *vertex_attr_desc;
  const uint32_t vertex_attr_desc_count;
  const bool use_push_constant;
  const uint32_t push_constant_size;
}lji_gfx_Pipeline_Create_Info;

typedef struct lji_gfx_Context lji_gfx_Context;
typedef struct lji_gfx_Pipeline lji_gfx_Pipeline;
typedef struct lji_gfx_Buffer lji_gfx_Buffer;

lji_gfx_Context *lji_gfx_create_context(const char *app_name);
// The Graphics Context takes ownership of the surface
bool lji_gfx_context_init(lji_gfx_Context *ctx, VkSurfaceKHR surface, uint32_t window_width, const uint32_t window_height, uint32_t requested_queues);
void lji_gfx_context_begin_frame(lji_gfx_Context *ctx);
void lji_gfx_context_end_frame(lji_gfx_Context *ctx);
void lji_gfx_context_begin_command(lji_gfx_Context *ctx);
void lji_gfx_context_end_command(lji_gfx_Context *ctx);
void lji_gfx_context_draw(lji_gfx_Context *ctx, const uint32_t vertex_count, const  uint32_t instance_count, const uint32_t first_vertex, const uint32_t first_instance);
lji_gfx_Pipeline *lji_gfx_context_create_pipeline(lji_gfx_Context *ctx, lji_gfx_Pipeline_Create_Info *pipeline_create_info);
void lji_gfx_context_bind_pipeline(lji_gfx_Context *ctx, lji_gfx_Pipeline *pipeline);
void lji_gfx_context_free_pipeline(lji_gfx_Context *ctx, lji_gfx_Pipeline *pipeline);
lji_gfx_Buffer *lji_gfx_context_create_buffer(lji_gfx_Context *ctx, const void *data, const uint32_t size, const uint32_t usage_flags);
bool lji_gfx_context_upload_buffer(lji_gfx_Context *ctx, lji_gfx_Buffer *buffer);
void lji_gfx_context_bind_buffer(lji_gfx_Context *ctx, lji_gfx_Buffer *buffer);
void lji_gfx_context_free_buffer(lji_gfx_Context *ctx, lji_gfx_Buffer *buffer);
void lji_gfx_context_push_constant(lji_gfx_Context *ctx, lji_gfx_Pipeline *pipeline, const void *data, uint32_t size);
void lji_gfx_context_set_window_size(lji_gfx_Context *ctx, const uint32_t width, const uint32_t height);
VkInstance lji_gfx_context_get_vk_instance(const lji_gfx_Context *ctx);
const char *lji_gfx_context_get_app_name(const gfx_Context *ctx);
void lji_gfx_context_free(lji_gfx_Context *ctx);

#ifdef LJI_GFX_IMPLEMENTATION
#include "lji_gfx.c"
#endif

#endif //LJI_GFX_H



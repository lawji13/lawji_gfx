#ifndef LJI_GFX_H
#define LJI_GFX_H

#include <vulkan/vulkan.h>
#include <stdint.h>

#ifndef LJI_NO_STRIP
#define gfx_Context lji_gfx_Context
#define gfx_Pipeline lji_gfx_Pipeline
#define gfx_Buffer lji_gfx_Buffer
#define gfx_Queue_Type lji_gfx_Queue_Type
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
#define gfx_context_set_window_size lji_gfx_context_set_window_size
#define gfx_context_get_vk_instance lji_gfx_context_get_vk_instance
#define gfx_context_get_app_name lji_gfx_context_get_app_name
#define gfx_context_free lji_gfx_context_free
#endif

enum lji_gfx_Queue_Type {
  GRAPHICS_QUEUE = 1u << 0,
  COMPUTE_QUEUE   = 1u << 1,
  TRANSFER_QUEUE = 1u << 2,
};

enum lji_gfx_Buffer_Usage_Type {
  VERTEX                = 1u << 1,
  INDEX                 = 1u << 2,
  SHADER_DEVICE_ADDRESS = 1u << 3,
};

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
lji_gfx_Pipeline *lji_gfx_context_create_pipeline(lji_gfx_Context *ctx, const uint32_t *vertex_shader_source, const size_t vertex_shader_source_size, const uint32_t *fragment_shader_source, const size_t fragment_shader_source_size);
void lji_gfx_context_bind_pipeline(lji_gfx_Context *ctx, lji_gfx_Pipeline *pipeline);
void lji_gfx_context_free_pipeline(lji_gfx_Context *ctx, lji_gfx_Pipeline *pipeline);
lji_gfx_Buffer *lji_gfx_context_create_buffer(lji_gfx_Context *ctx, void *data, uint32_t size, uint32_t usage_flags);
bool lji_gfx_context_upload_buffer(lji_gfx_Context *ctx, lji_gfx_Buffer *buffer);
void lji_gfx_context_bind_buffer(lji_gfx_Context *ctx, lji_gfx_Buffer *buffer);
void lji_gfx_context_free_buffer(lji_gfx_Context *ctx, lji_gfx_Buffer *buffer);
void lji_gfx_context_set_window_size(lji_gfx_Context *ctx, const uint32_t width, const uint32_t height);
VkInstance lji_gfx_context_get_vk_instance(const lji_gfx_Context *ctx);
const char *lji_gfx_context_get_app_name(const gfx_Context *ctx);
void lji_gfx_context_free(lji_gfx_Context *ctx);

#endif //LJI_GFX_H

#include "../lji_gfx.h"
#include "util.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_vulkan.h>

#include <stdio.h>
#include <stdlib.h>

const char *app_name = "GFX TEST";
SDL_Window *window = NULL;
int window_width = 800;
int window_height = 600;
VkSurfaceKHR surface;

static void create_window()
{
  printf("INFO: Creating Window...\n");
  SDL_Init(SDL_INIT_VIDEO);

  if(NULL == (window = SDL_CreateWindow(app_name, window_width, window_height, SDL_WINDOW_VULKAN | SDL_WINDOW_RESIZABLE))) {
    fprintf(stderr, "ERROR: Could not create window: %s\n", SDL_GetError());
    exit(1);
  }

  SDL_SetWindowRelativeMouseMode(window, true);
}


int main(int, char **)
{
  create_window();

  gfx_Context *ctx = gfx_create_context(app_name);
  if (!ctx) {
    return 1;
  }
  printf("%p\napp_name: %s\n", ctx, gfx_context_get_app_name(ctx));
  SDL_Vulkan_CreateSurface(window, gfx_context_get_vk_instance(ctx), NULL, &surface);

  gfx_context_init(ctx, surface, window_width, window_height, GRAPHICS_QUEUE | COMPUTE_QUEUE);

  float triangle[] = {0.0f, -0.5f, 0.0f, 1.0f, 0.0f, 0.0f,
                      0.5f,  0.5f, 0.0f, 0.0f, 1.0f, 0.0f,
                      -0.5f, 0.5f, 0.0f, 0.0f, 0.0f, 1.0f};

  gfx_Buffer *vertex_buffer = gfx_context_create_buffer(ctx, triangle, sizeof(triangle), VERTEX);
  if (!vertex_buffer) {
    return 1;
  }

  gfx_context_upload_buffer(ctx, vertex_buffer);

  FileInfo vert_source = get_file_info("./examples/shaders/vert.spv");
  FileInfo frag_source = get_file_info("./examples/shaders/frag.spv");
  
  gfx_Pipeline *pipeline = lji_gfx_context_create_pipeline(ctx, (const uint32_t *)vert_source.content, vert_source.size, (const uint32_t *) frag_source.content, frag_source.size);


  bool quit = false;

  while(!quit) {
    SDL_Event event;
    while(SDL_PollEvent(&event)) {
      switch(event.type) {
      case SDL_EVENT_QUIT:
        quit = true;
        break;
      case SDL_EVENT_WINDOW_RESIZED:
        SDL_GetWindowSize(window, &window_width, &window_height);
        gfx_context_set_window_size(ctx, window_width, window_height);
        break;
      case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:

        SDL_GetWindowSize(window, &window_width, &window_height);
        gfx_context_set_window_size(ctx, window_width, window_height);
        break;
      default:
        continue;
      }
    }

    gfx_context_begin_frame(ctx);
    gfx_context_begin_command(ctx);
    gfx_context_bind_pipeline(ctx, pipeline);
    gfx_context_bind_buffer(ctx, vertex_buffer);
    gfx_context_draw(ctx, 3, 1, 0, 0);
    gfx_context_end_command(ctx);
    gfx_context_end_frame(ctx);
  }

  free(vert_source.content);
  free(frag_source.content);
  gfx_context_free_pipeline(ctx, pipeline);
  gfx_context_free_buffer(ctx, vertex_buffer);
  gfx_context_free(ctx);

  return 0;
}

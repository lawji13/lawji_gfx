#define LJI_GFX_IMPLEMENTATION
#include <lji_gfx.h>
#include <util.h>

#include <SDL3/SDL.h>
#include <SDL3/SDL_vulkan.h>
#include <cglm/cglm.h>

#include <stdio.h>
#include <stdlib.h>
#include <math.h>

const char *app_name = "Push Constant Test";
SDL_Window *window = NULL;
int window_width = 800;
int window_height = 600;
VkSurfaceKHR surface;

typedef struct push_consant {
  mat4 model;
  mat4 proj;
}push_constant;

const float vertices[] = {
  -0.5f, -0.5f, -0.5f, 1.0f, 0.0f, 0.0f,
   0.5f,  0.5f, -0.5f, 1.0f, 0.0f, 0.0f,
   0.5f, -0.5f, -0.5f, 1.0f, 0.0f, 0.0f,
   0.5f,  0.5f, -0.5f, 1.0f, 0.0f, 0.0f,
  -0.5f, -0.5f, -0.5f, 1.0f, 0.0f, 0.0f,
  -0.5f,  0.5f, -0.5f, 1.0f, 0.0f, 0.0f,

  -0.5f, -0.5f,  0.5f, 0.0f, 0.0f, 1.0f,
   0.5f, -0.5f,  0.5f, 0.0f, 0.0f, 1.0f,
   0.5f,  0.5f,  0.5f, 0.0f, 0.0f, 1.0f,
   0.5f,  0.5f,  0.5f, 0.0f, 0.0f, 1.0f,
  -0.5f,  0.5f,  0.5f, 0.0f, 0.0f, 1.0f,
  -0.5f, -0.5f,  0.5f, 0.0f, 0.0f, 1.0f,

  -0.5f,  0.5f,  0.5f, 1.0f, 0.0f, 0.0f,
  -0.5f,  0.5f, -0.5f, 1.0f, 0.0f, 0.0f,
  -0.5f, -0.5f, -0.5f, 1.0f, 0.0f, 0.0f,
  -0.5f, -0.5f, -0.5f, 1.0f, 0.0f, 0.0f,
  -0.5f, -0.5f,  0.5f, 1.0f, 0.0f, 0.0f,
  -0.5f,  0.5f,  0.5f, 1.0f, 0.0f, 0.0f,

   0.5f,  0.5f,  0.5f, 1.0f, 0.0f, 0.0f,
   0.5f, -0.5f, -0.5f, 1.0f, 0.0f, 0.0f,
   0.5f,  0.5f, -0.5f, 1.0f, 0.0f, 0.0f,
   0.5f, -0.5f, -0.5f, 1.0f, 0.0f, 0.0f,
   0.5f,  0.5f,  0.5f, 1.0f, 0.0f, 0.0f,
   0.5f, -0.5f,  0.5f, 1.0f, 0.0f, 0.0f,

  -0.5f, -0.5f, -0.5f, 0.0f, 1.0f, 0.0f,
   0.5f, -0.5f, -0.5f, 0.0f, 1.0f, 0.0f, 
   0.5f, -0.5f,  0.5f, 0.0f, 1.0f, 0.0f, 
   0.5f, -0.5f,  0.5f, 0.0f, 1.0f, 0.0f, 
  -0.5f, -0.5f,  0.5f, 0.0f, 1.0f, 0.0f,
  -0.5f, -0.5f, -0.5f, 0.0f, 1.0f, 0.0f,

  -0.5f,  0.5f, -0.5f, 0.0f, 1.0f, 0.0f,
   0.5f,  0.5f,  0.5f, 0.0f, 1.0f, 0.0f, 
   0.5f,  0.5f, -0.5f, 0.0f, 1.0f, 0.0f, 
   0.5f,  0.5f,  0.5f, 0.0f, 1.0f, 0.0f, 
  -0.5f,  0.5f, -0.5f, 0.0f, 1.0f, 0.0f,
  -0.5f,  0.5f,  0.5f, 0.0f, 1.0f, 0.0f,
};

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

  gfx_Buffer *vertex_buffer = gfx_context_create_buffer(ctx, vertices, sizeof(vertices), VERTEX_BUFFER_TYPE);
  if (!vertex_buffer) {
    return 1;
  }

  gfx_context_upload_buffer(ctx, vertex_buffer);

  FileInfo vert_source = get_file_info("./shaders/vert.spv");
  FileInfo frag_source = get_file_info("./shaders/frag.spv");

  gfx_Vertex_Attribute_Desc vertex_attribute_desc[] = {
    {.binding = 0,
     .location = 0,
     .format = THREE_FLOATS,
     .offset = 0,
    },
    {.binding = 0,
     .location = 1,
     .format = THREE_FLOATS,
     .offset = sizeof(float) * 3,
    }
  };

  gfx_Shader_Desc shader_descs[] = {
    {
      .type = VERTEX_SHADER_TYPE,
      .entry_point = "main",
      .shader_src = (uint32_t *) vert_source.content,
      .shader_size = vert_source.size,
    },
    {
      .type = FRAGMENT_SHADER_TYPE,
      .entry_point = "main",
      .shader_src = (uint32_t *) frag_source.content,
      .shader_size = frag_source.size,
    },
  };

  float angle = 0;
  push_constant p = {0};
  glm_mat4_identity(p.model);
  glm_translate(p.model, (vec3){0.0f, 0.0f, -5.0f});
  glm_rotate(p.model, angle, (vec3) {1.0f, 0.0f, 1.0f});

  glm_perspective(glm_rad(45.0f), window_width / (float) window_height, 0.1f, 1000.0f, p.proj);  
  
  gfx_Pipeline_Create_Info pipeline_create_info = {
    .shader_descs = shader_descs,
    .shader_count = 2,
    .vertex_stride = sizeof(float) * 6,
    .vertex_attr_desc = &vertex_attribute_desc[0],
    .vertex_attr_desc_count = 2,
    .use_push_constant = true,
    .push_constant_size = sizeof(push_constant),
  };
  
  gfx_Pipeline *pipeline = lji_gfx_context_create_pipeline(ctx, &pipeline_create_info);

  uint64_t previous_time = 0;
  uint64_t current_time = 0;
  float delta_time = 0.0f;
  float delta_rot = 1.0f;
  bool quit = false;
  while(!quit) {
    current_time = SDL_GetTicks();
    delta_time = (current_time - previous_time)/1000.0f;
    previous_time = current_time;
    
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

    angle = fmodf((angle + delta_rot), 2*M_PI) * delta_time;
    glm_rotate(p.model, angle, (vec3) {1.0f, 0.0f, 1.0f});

    gfx_context_begin_frame(ctx);
    gfx_context_begin_command(ctx);
    gfx_context_bind_pipeline(ctx, pipeline);
    gfx_context_bind_buffer(ctx, vertex_buffer);
    gfx_context_push_constant(ctx, pipeline, &p, sizeof(p));
    gfx_context_draw(ctx, 36, 1, 0, 0);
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

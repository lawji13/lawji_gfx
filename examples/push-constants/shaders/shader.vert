#version 460

layout(push_constant) uniform PushConstants {
  mat4 transformation;
  mat4 persp;
} pc;

layout(location = 0) in vec3 in_pos;
layout(location = 1) in vec3 in_color;

layout(location = 0) out vec4 out_color;

void main()
{
  gl_Position = pc.persp * pc.transformation * vec4(in_pos, 1.0);
  out_color = vec4(in_color, 1.0);
}

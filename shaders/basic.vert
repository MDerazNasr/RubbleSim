#version 330 core

layout(location = 0) in vec3 position;
layout(location = 1) in vec3 normal;
layout(location = 2) in vec2 uv; // where in the texture (P7.2)
// Per copy, when drawing many copies in one call (P8.6): its model matrix,
// normal matrix and colour, instead of the uniforms below.
layout(location = 3) in mat4 instanceModel;  // locations 3 to 6
layout(location = 7) in mat3 instanceNormal; // locations 7 to 9
layout(location = 10) in vec3 instanceColor;

uniform bool instanced;    // read the per-copy attributes, or the uniforms
uniform mat4 model;        // model space -> world space
uniform mat3 normalMatrix; // the same for normals (see normalMatrix in Transform.h)
uniform vec3 objectColor;  // a tint when textured, else the colour
uniform mat4 view;         // world space -> view space (relative to the camera)
uniform mat4 projection;   // view space  -> clip space

out vec3 worldNormal;
out vec3 worldPosition; // for textures that repeat in metres (P7.6)
out vec2 textureCoord;
out vec3 color;

void main() {
  mat4 m = instanced ? instanceModel : model;
  vec4 world = m * vec4(position, 1.0);
  gl_Position = projection * view * world;
  worldNormal = (instanced ? instanceNormal : normalMatrix) * normal;
  color = instanced ? instanceColor : objectColor;
  worldPosition = world.xyz;
  textureCoord = uv;
}

#version 330 core

layout(location = 0) in vec3 position;
layout(location = 1) in vec3 normal;
layout(location = 2) in vec2 uv; // where in the texture (P7.2)

uniform mat4 model;        // model space -> world space
uniform mat3 normalMatrix; // the same for normals (see normalMatrix in Transform.h)
uniform mat4 view;         // world space -> view space (relative to the camera)
uniform mat4 projection;   // view space  -> clip space

out vec3 worldNormal;
out vec2 textureCoord;

void main() {
  gl_Position = projection * view * model * vec4(position, 1.0);
  worldNormal = normalMatrix * normal;
  textureCoord = uv;
}

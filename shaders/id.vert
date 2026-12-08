#version 330 core

// The object-ID pass (P9.4): the same geometry as basic.vert, but instead
// of a colour each copy carries the number of the object it shows.
layout(location = 0) in vec3 position;
layout(location = 2) in vec2 uv;
layout(location = 3) in mat4 instanceModel; // locations 3 to 6
layout(location = 11) in uint instanceId;   // object id + 1; 0 = none

uniform mat4 view;
uniform mat4 projection;

out vec2 textureCoord;
// "flat": an integer can't be blended between corners, so the whole
// triangle takes the value of its first corner, unchanged.
flat out uint objectId;

void main() {
  gl_Position = projection * view * instanceModel * vec4(position, 1.0);
  textureCoord = uv;
  objectId = instanceId;
}

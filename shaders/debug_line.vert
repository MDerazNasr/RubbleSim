#version 330 core

layout(location = 0) in vec3 position; // already in world space
layout(location = 1) in vec3 color;

uniform mat4 view;
uniform mat4 projection;

out vec3 lineColor;

// Debug lines often lie exactly on a surface (an object's bounds on its
// faces): equal depths make the line and the surface fight for each pixel
// ("z-fighting"). Moving each end 0.3% of the way towards the camera, along
// its line of sight, keeps it on the same pixel but just in front.
const float towardsCamera = 0.003;

void main() {
  lineColor = color;
  vec4 seen = view * vec4(position, 1.0); // the camera is at the origin here
  seen.xyz *= 1.0 - towardsCamera;
  gl_Position = projection * seen;
}

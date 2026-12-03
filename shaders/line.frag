#version 330 core

uniform vec3 lineColor; // lines are not lit: they have no surface to face a light

out vec4 fragmentColor;

void main() {
  fragmentColor = vec4(lineColor, 1.0);
}

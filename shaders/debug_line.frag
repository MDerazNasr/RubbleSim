#version 330 core

in vec3 lineColor; // each line's own colour, not lit

out vec4 fragmentColor;

void main() {
  fragmentColor = vec4(lineColor, 1.0);
}

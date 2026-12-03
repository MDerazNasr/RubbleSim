#version 330 core

in vec3 vertexNormal;
out vec4 fragmentColor;

void main() {
  // Debug colouring until lighting (P1.8): map each normal component from
  // [-1, 1] to [0, 1], so faces pointing different ways get different colours.
  fragmentColor = vec4(normalize(vertexNormal) * 0.5 + 0.5, 1.0);
}

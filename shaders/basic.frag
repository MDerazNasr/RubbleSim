#version 330 core

in vec3 worldNormal;

uniform vec3 objectColor;
uniform vec3 directionToLight; // unit vector, world space; the same everywhere

out vec4 fragmentColor;

// Light from every direction at once, so faces turned away are not black.
const float ambient = 0.25;
const float diffuseStrength = 0.75;

void main() {
  // Lambert: brightness is the cosine of the angle between the surface normal
  // and the light. Faces turned away would be negative, so stop at 0.
  // Interpolation and scaling change a normal's length, so normalize it again.
  float diffuse = max(dot(normalize(worldNormal), directionToLight), 0.0);
  fragmentColor = vec4(objectColor * (ambient + diffuseStrength * diffuse), 1.0);
}

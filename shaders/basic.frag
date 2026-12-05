#version 330 core

in vec3 worldNormal;
in vec2 textureCoord;

uniform vec3 objectColor;      // a tint when textured, else the colour
uniform vec3 directionToLight; // unit vector, world space; the same everywhere
uniform bool useTexture;       // P7.2
uniform sampler2D albedo;      // the object's picture (texture unit 0)

out vec4 fragmentColor;

// Light from every direction at once, so faces turned away are not black.
const float ambient = 0.25;
const float diffuseStrength = 0.75;

void main() {
  vec3 surface = objectColor;
  if (useTexture) {
    vec4 texel = texture(albedo, textureCoord);
    // Clear pixels are holes (cut-out shapes): draw nothing there, not even
    // depth, so what's behind shows through.
    if (texel.a < 0.5) {
      discard;
    }
    surface = texel.rgb * objectColor;
  }
  // Lambert: brightness is the cosine of the angle between the surface normal
  // and the light. Faces turned away would be negative, so stop at 0.
  // Interpolation and scaling change a normal's length, so normalize it again.
  float diffuse = max(dot(normalize(worldNormal), directionToLight), 0.0);
  fragmentColor = vec4(surface * (ambient + diffuseStrength * diffuse), 1.0);
}

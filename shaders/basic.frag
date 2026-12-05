#version 330 core

in vec3 worldNormal;
in vec3 worldPosition;
in vec2 textureCoord;

uniform vec3 objectColor;      // a tint when textured, else the colour
uniform vec3 directionToLight; // unit vector, world space; the same everywhere
uniform bool useTexture;       // P7.2
uniform sampler2D albedo;      // the object's picture (texture unit 0)
// Above 0 (P7.6): ignore the shape's layout and repeat the texture across
// the surface every tileMetres, in world space, so a floor's planks are the
// same size however big the floor is.
uniform float tileMetres;

out vec4 fragmentColor;

// Light from every direction at once, so faces turned away are not black.
const float ambient = 0.25;
const float diffuseStrength = 0.75;

// World-space texture coordinates on the plane the surface faces most:
// the floor uses x and z; walls facing along z use x and y, walls facing
// along x use z and y. t counts down (pictures are stored top row first),
// so a wall's texture stands upright.
vec2 tiled(vec3 normal) {
  vec3 n = abs(normal);
  vec2 metres;
  if (n.y >= n.x && n.y >= n.z) {
    metres = worldPosition.xz;
  } else if (n.x >= n.z) {
    metres = vec2(worldPosition.z, -worldPosition.y);
  } else {
    metres = vec2(worldPosition.x, -worldPosition.y);
  }
  return metres / tileMetres;
}

void main() {
  vec3 normal = normalize(worldNormal);
  vec3 surface = objectColor;
  if (useTexture) {
    vec2 coord = tileMetres > 0.0 ? tiled(normal) : textureCoord;
    vec4 texel = texture(albedo, coord);
    // Clear pixels are holes (cut-out shapes): draw nothing there, not even
    // depth, so what's behind shows through.
    if (texel.a < 0.5) {
      discard;
    }
    surface = texel.rgb * objectColor;
  }
  // Lambert: brightness is the cosine of the angle between the surface normal
  // and the light. Faces turned away would be negative, so stop at 0.
  float diffuse = max(dot(normal, directionToLight), 0.0);
  fragmentColor = vec4(surface * (ambient + diffuseStrength * diffuse), 1.0);
}

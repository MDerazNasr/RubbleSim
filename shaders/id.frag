#version 330 core

in vec2 textureCoord;
flat in uint objectId;

uniform bool cutout;      // the texture has see-through holes to respect
uniform sampler2D albedo; // texture unit 0

// An unsigned integer output: written exactly, never blended or filtered.
out uint fragmentId;

void main() {
  // Holes in cut-out pictures (furniture edges) show what's behind, as in
  // the colour image, so the mask matches it pixel for pixel.
  if (cutout && texture(albedo, textureCoord).a < 0.5) {
    discard;
  }
  fragmentId = objectId;
}

# Lighting

Used in: P1.8 (basic lighting), every lit object after that.

## The problem

With one flat colour per object, a cube is just a blob: nothing tells your eye
where one face ends and the next begins. Shading each face by how it meets the
light gives the shape back.

## Directional light

The sun is so far away that its rays are parallel, so one **direction** describes
it everywhere. (A **point light**, such as a bulb, has a position: its direction
differs per point and it fades with distance.) RubbleSim stores the direction
**to** the light, as a unit vector in world space.

## Diffuse (Lambert) shading

A surface facing the light catches the most of it; a tilted one spreads the same
light over a larger area. The fraction is the cosine of the angle between the
surface **normal** n and the direction to the light l. For unit vectors:

```text
diffuse = max(dot(n, l), 0)
```

Facing away gives a negative cosine, so it stops at 0. Both vectors must have
length 1, or the result is scaled by their lengths.

## Ambient

Real light bounces around, so shadowed sides aren't black. The cheapest stand-in
is a constant: `colour · (ambient + strength · diffuse)`. RubbleSim uses 0.25 and
0.75, so a face pointing straight at the light shows its full colour.

## Transforming normals: the inverse transpose

Normals don't transform like points. Squash a slope sideways and it gets steeper;
multiplying its normal by the same matrix tips the normal the wrong way.

Derivation: a tangent t lies in the surface, so n · t = 0. The model matrix M
(3×3 part) turns t into M·t. We want a matrix N with (N·n) · (M·t) = 0. Written as
a matrix product that is nᵀ·Nᵀ·M·t = 0, which holds if Nᵀ·M = I. So
**N = (M⁻¹)ᵀ**, the inverse transpose.

- Rotation only: the inverse of a rotation is its transpose, so N = M.
- Uniform scale: only the length changes; normalizing fixes it.
- Uneven scale (a plank!): N is needed.
- The 3×3 part drops translation, because directions don't move.

Computed once per object on the CPU, not once per vertex.

## What's missing

Specular highlights (Blinn-Phong), shadows, and physically based materials.
RubbleSim also doesn't convert colours to **sRGB** (gamma correction), so the
middle tones look darker than they would in real light.

## How to say it in an interview

> "One directional light with Lambert diffuse plus constant ambient, evaluated per
> fragment in world space. Normals use the inverse transpose of the model matrix,
> because objects are unit shapes with non-uniform scale and the plain model
> matrix would tilt their normals off the surface."

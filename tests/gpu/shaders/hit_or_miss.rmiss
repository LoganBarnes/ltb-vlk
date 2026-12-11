#version 460
#extension GL_EXT_ray_tracing : require

// Blue where a ray hits nothing.

layout(location = 0) rayPayloadInEXT vec4 color;

void main() {
    color = vec4(0.0, 0.0, 1.0, 1.0);
}

#version 460
#extension GL_EXT_ray_tracing : require

// Red where a ray hits a triangle, with the instance's custom index (0 to 255) as green.

layout(location = 0) rayPayloadInEXT vec4 color;

void main() {
    color = vec4(1.0, float(gl_InstanceCustomIndexEXT) / 255.0, 0.0, 1.0);
}

#version 450

// Fills every fragment with the color in the uniform buffer.

layout(binding = 0) uniform ColorUniforms
{
    vec4 color;
} uniforms;

layout(location = 0) out vec4 out_color;

void main()
{
    out_color = uniforms.color;
}

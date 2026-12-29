#version 450

layout(location = 0) out vec3 fragColor;

// Tetrahedron vertices
vec3 vertices[4] = vec3[](
    vec3( 0.0, -0.8,  0.0),
    vec3( 0.8,  0.5, -0.5),
    vec3(-0.8,  0.5, -0.5),
    vec3( 0.0,  0.5,  0.8)
);

// Triangle indices
int indices[12] = int[](
    0, 1, 2,
    0, 3, 1,
    0, 2, 3,
    1, 3, 2
);

vec3 colors[4] = vec3[](
    vec3(1.0, 0.2, 0.2),
    vec3(0.2, 0.8, 0.3),
    vec3(0.2, 0.4, 1.0),
    vec3(1.0, 0.8, 0.2)
);

void main()
{
    vec3 pos = vertices[indices[gl_VertexIndex]];

    // Rotate around the Y axis
    float angle = 0.6;

    float x = pos.x * cos(angle) + pos.z * sin(angle);
    float z = -pos.x * sin(angle) + pos.z * cos(angle);

    pos.x = x;
    pos.z = z;

    // Apply perspective projection
    float depth = pos.z + 3.0;

    gl_Position = vec4(
        pos.x * 1.2,
        pos.y * 1.6,
        depth - 0.1,
        depth
    );

    fragColor = colors[gl_VertexIndex / 3];
}
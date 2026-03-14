#version 330 core
layout (location = 0) in vec2 aPos; // position (vec2)
layout (location = 1) in vec2 aTexCoords; // texcoords (vec2)

out vec2 TexCoords; // specify a color output to the fragment shader
uniform mat4 model;
uniform mat4 projection;

void main()
{
    TexCoords = aTexCoords;
    gl_Position = projection*model*vec4(aPos, 0.0, 1.0);
}


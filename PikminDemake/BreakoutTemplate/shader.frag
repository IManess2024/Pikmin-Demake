#version 330 core

in vec2 TexCoords;

out vec4 FragColor;

uniform sampler2D image;
uniform vec3 spriteColor;

  
// in vec4 vertexColor; // the input variable from the vertex shader (same name and same type)  

void main()
{
    FragColor = vec4(spriteColor, 1.0)*texture(image, TexCoords);
} 
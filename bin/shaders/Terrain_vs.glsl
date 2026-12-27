#version 130

/* Bridge Command terrain vertex shader (OpenGL)
   BCTerrainSceneNode pre-transforms terrain vertices and normals into world
   space and renders them with an identity world matrix, so gl_Vertex and
   gl_Normal are already in world space (metres). */

varying vec3 vWorldPos;
varying vec3 vWorldNormal;
varying vec2 vBaseTexCoord;
varying float vViewDistance;

void main()
{
    vWorldPos = gl_Vertex.xyz;
    vWorldNormal = gl_Normal;
    vBaseTexCoord = gl_MultiTexCoord0.xy;

    vec4 viewPosition = gl_ModelViewMatrix * gl_Vertex;
    vViewDistance = length(viewPosition.xyz);

    gl_Position = gl_ModelViewProjectionMatrix * gl_Vertex;
}

#version 130

    /*Shader for Open GL*/
    /*Based on shader for realisticWaterSceneNode:
    Copyright (c) 2007, elvman

    All rights reserved.

    Redistribution and use in source and binary forms, with or without modification, are permitted provided that the following conditions are met:
    Redistributions of source code must retain the above copyright notice, this list of conditions and the following disclaimer.
    Redistributions in binary form must reproduce the above copyright notice, this list of conditions and the following disclaimer in the documentation and/or other materials provided with the distribution.

    THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
    "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
    LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
    A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT OWNER OR
    CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
    EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
    PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR
    PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF
    LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING
    NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
    SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
    */

    uniform mat4 matViewInverse; //We need to move the normal into world space so the reflections are accurate
    uniform mat4 WorldReflectionViewProj; // World * Reflection View * Projection transformation

    //varying vec3 reflectionMapTexCoord;
    varying vec3 Normal;
    varying vec3 ViewDirection;
    varying vec3 WorldPosition;
    varying float WaveHeight;
    
    void main()
    {
       gl_Position = ftransform();

       // Compute world-space normal and accurate view vector (surface -> camera)
       vec3 viewNormal = gl_NormalMatrix * gl_Normal;
       Normal = normalize((matViewInverse * vec4(viewNormal, 0.0)).xyz);

       vec4 viewPos = gl_ModelViewMatrix * gl_Vertex;
       WorldPosition = (matViewInverse * viewPos).xyz;
       vec3 viewDirInView = normalize(-viewPos.xyz);
       ViewDirection = normalize((matViewInverse * vec4(viewDirInView, 0.0)).xyz);

       WaveHeight = gl_Vertex.y;
    }


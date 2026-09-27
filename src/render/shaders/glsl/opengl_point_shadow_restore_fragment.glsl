#version 330 core
uniform sampler2DArray uStaticDepth;
uniform int uRestoreSlice;
void main()
{
    gl_FragDepth = texelFetch(uStaticDepth, ivec3(ivec2(gl_FragCoord.xy), uRestoreSlice), 0).r;
}

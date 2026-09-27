#version 330 core
// Rectangle in normalized device coordinates (x0, y0, x1, y1).
uniform vec4 uRestoreRect;
void main()
{
    vec2 corner = vec2(gl_VertexID & 1, gl_VertexID >> 1);
    gl_Position = vec4(mix(uRestoreRect.xy, uRestoreRect.zw, corner), 0.0, 1.0);
}

// Metal twin of SoftLighting.vsh: the quad over the frame
vertex O2RasterizerData vertexShader(uint vertexID [[vertex_id]],
                                     constant O2VertexIn* vertices [[buffer(0)]],
                                     constant O2Uniforms& uniforms [[buffer(1)]])
{
    O2VertexIn input = vertices[vertexID];

    O2RasterizerData output;
    output.position = uniforms.mvpMatrix*float4(input.x, input.y, input.z, 1.0);
    output.color = o2_unpackColor(input.color);
    output.texCoords = input.texCoord0;
    output.texCoords2 = input.texCoord0;
    output.texCoords3 = input.texCoord0;
    output.normal = input.normal;
    return output;
}

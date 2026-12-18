// Scene pass, reversed depth, no depth writes. Positions are relative to the
// overlay camera. Pixel-sized details follow the same anchor as the geometry.
struct Varying {
    float4 position : SV_Position;
    float4 color : COLOR0;
    noperspective float2 uv : TEXCOORD0;
    nointerpolation uint2 size : TEXCOORD1;
};
ByteAddressBuffer vertices : register(t0, space0);
cbuffer Scene : register(b0, space1) { column_major float4x4 viewProj; };
cbuffer Overlay : register(b1, space1) { float4 origin; uint2 atlasSize; };
Varying world_vs(uint id : SV_VertexID) {
    uint i = id * 32;
    float3 xyz = asfloat(vertices.Load3(i));
    uint c = vertices.Load(i+12);
    Varying o;
    o.position = mul(viewProj, float4(xyz + origin.xyz, 1));
    o.position.xy += asfloat(vertices.Load2(i+16)) * o.position.w;
    o.color = float4(c & 255, (c>>8)&255, (c>>16)&255, c>>24) / 255.0;
    o.uv = asfloat(vertices.Load2(i+24));
    o.size = atlasSize;
    return o;
}
ByteAddressBuffer atlas : register(t0, space2);
float alpha(int2 p, uint2 size) {
    uint2 at = clamp(p, int2(0,0), int2(size)-1);
    uint i = at.y*size.x + at.x;
    return ((atlas.Load(i & ~3u) >> ((i & 3u)*8)) & 255u) / 255.0;
}
struct Targets { float4 color : SV_Target0; float4 auxiliary : SV_Target1; };
Targets world_fs(Varying input) {
    float2 p = input.uv * input.size - 0.5;
    int2 a = int2(floor(p));
    float2 f = frac(p);
    float coverage = lerp(lerp(alpha(a,input.size),alpha(a+int2(1,0),input.size),f.x),
                          lerp(alpha(a+int2(0,1),input.size),alpha(a+1,input.size),f.x),f.y);
    Targets o;
    o.color = float4(input.color.rgb, input.color.a * coverage);
    o.auxiliary = 0;
    return o;
}

cbuffer SceneCB : register(b0)
{
    matrix world;
    matrix viewProj;
};

struct VS_IN
{
    float3 pos : POSITION;
    float3 normal : NORMAL;
    float2 uv : TEXCOORD0;
};

struct VS_OUT
{
    float4 pos : SV_POSITION;
    float3 normal : NORMAL;
    float2 uv : TEXCOORD0;
};

VS_OUT main(VS_IN vin)
{
    VS_OUT vout;
    float4 worldPos = mul(float4(vin.pos, 1), world);
    vout.pos = mul(worldPos, viewProj);
    vout.normal = mul((float3x3) world, vin.normal);
    vout.uv = vin.uv;
    return vout;
}

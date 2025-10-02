struct PS_IN
{
    float4 pos : SV_Position;
    float2 uv : TEXCOORD0;
    float4 color : COLOR0;
};

Texture2D tex : register(t0);
SamplerState samp : register(s0);

float4 FishEye(in float2 OriginalUV : TEXCOORD0) : COLOR
{
    half2 pos = OriginalUV * 2.0 - 1.0;
    half p = length(pos);
    pos = (1 + 1.0f * p * p) / (1 + 2 * 1.0f) * pos;
 
    return tex.Sample(samp, pos * 0.5 + 0.5);
}

float4 main(PS_IN pin) : SV_TARGET
{
    float4 color = float4(0.0f, 0.0f, 0.0f, 1.0f);
    color = FishEye(pin.uv);
    
    return color;
}
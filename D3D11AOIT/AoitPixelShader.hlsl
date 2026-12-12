cbuffer ObjectCBuffer : register(b0)
{
    float4x4 worldMatrix;
    float4x4 worldInverseTranspose;
    float4 color;
};

cbuffer GlobalCBuffer : register(b1)
{
    float4x4 view;
    float4x4 viewProjection;
}

struct VsOut
{
    float4 position : SV_POSITION0;
    float3 normal : NORMAL;
    float2 texcoord : TEXCOORD;
};

float4 main(VsOut input) : SV_TARGET
{
    float3 normal = normalize(input.normal);
    float3 lightDirection = float3(0.0f, 0.0f, -1.0f);
    float diffuse = saturate(dot(normal, lightDirection));
    float lighting = 0.2f + 0.8f * diffuse;

    return float4(color.rgb * lighting, color.a);
}

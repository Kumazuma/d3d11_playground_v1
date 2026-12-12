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
	return float4(color.xyz, 1.0f);
}

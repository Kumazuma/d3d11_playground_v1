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

struct StaticMeshVertex
{
    float3 position : POSITION;
    float3 normal : NORMAL;
    float2 uv : TEXCOORD0;
};

struct VsOut
{
    float4 position : SV_POSITION;
    float3 normal : NORMAL;
    float2 texcoord : TEXCOORD;
};

VsOut main(StaticMeshVertex v)
{
    VsOut output;
    float4 pos = float4(v.position, 1.0f);
    pos = mul(pos, worldMatrix);
    pos = mul(pos, viewProjection);
	output.position = pos;

    float3 normal = normalize(mul((float3x3) worldInverseTranspose, v.normal));
    normal = mul((float3x3) view, normal);
    output.normal = normal;

    output.texcoord = v.uv;
	return output;
}

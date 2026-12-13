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

RasterizerOrderedTexture2D<float4> aoitDepth : register(u0);
RasterizerOrderedTexture2D<unorm float4> aoitRed : register(u1);
RasterizerOrderedTexture2D<unorm float4> aoitGreen : register(u2);
RasterizerOrderedTexture2D<unorm float4> aoitBlue : register(u3);
RasterizerOrderedTexture2D<unorm float4> aoitAlpha : register(u4);
RasterizerOrderedTexture2D<uint> aoitNodeCount : register(u5);

Texture2D depthTexture : register(t0);
Texture2D redTexture : register(t1);
Texture2D greenTexture : register(t2);
Texture2D blueTexture : register(t3);
Texture2D alphaTexture : register(t4);
Texture2D<uint> nodeCountTexture : register(t5);

[earlydepthstencil]
void PsMain(VsOut input)
{
    float3 normal = normalize(input.normal);
    float3 lightDirection = float3(0.0f, 0.0f, -1.0f);
    float diffuse = saturate(dot(normal, lightDirection));
    float lighting = 0.2f + 0.8f * diffuse;

    float4 pixel = float4(color.rgb * lighting, color.a);
    float4 redElements = aoitRed[input.position.xy];
    float4 blueElements = aoitBlue[input.position.xy];
    float4 greenElements = aoitGreen[input.position.xy];
    float4 alphaElements = aoitAlpha[input.position.xy];
    float4 depthElements = aoitDepth[input.position.xy];
    uint nodeCount = aoitNodeCount[input.position.xy];
    if (nodeCount == 0)
    {
        redElements.r = pixel.r;
        greenElements.r = pixel.g;
        blueElements.r = pixel.b;
        alphaElements.r = pixel.a;
        depthElements.r = input.position.z;
        nodeCount = 1;
    }

    aoitRed[input.position.xy] = redElements;
    aoitBlue[input.position.xy] = blueElements;
    aoitGreen[input.position.xy] = greenElements;
    aoitAlpha[input.position.xy] = alphaElements;
    aoitDepth[input.position.xy] = depthElements;
    aoitNodeCount[input.position.xy] = nodeCount;
}

float4 PsResolveMain(float4 position : SV_POSITION) : SV_TARGET
{
    float4 redElements = redTexture[position.xy];
    float4 blueElements = blueTexture[position.xy];
    float4 greenElements = greenTexture[position.xy];
    float4 alphaElements = alphaTexture[position.xy];
    float4 depthElements = depthTexture[position.xy];
    uint nodeCount = nodeCountTexture[position.xy];

    if (nodeCount == 0)
    {
        discard;
    }

    float4 color = float4(0.0f, 0.0f, 0.0f, 0.0f);
    if (nodeCount == 1)
    {
        color.r = redElements.r;
        color.g = greenElements.r;
        color.b = blueElements.r;
        color.a = alphaElements.r;
    }

    color.a = 1.0f;
    return color;
}

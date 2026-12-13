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

uint FindProfitNode(uint nodeCount, uint2 xy, float depth)
{
    float4 depthList = aoitDepth[xy];
    for (uint i = 0; i < nodeCount; ++i)
    {
        if (depth < depthList[i])
            return i;
    }
    
    return nodeCount;
}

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
    if (nodeCount == 4)
    {
        float4 rgba[5];
        float depthNodes[5];
        uint index = 4;
        uint slot = 0;
        float minDepth = 1.f;
        [unroll]
        for (slot = 0; slot < 4; ++slot)
        {
            if (depthElements[slot] > input.position.z)
            {
                index = slot;
                break;
            }
        }

        slot = 0;
        for (uint i = 0; i < 5; ++i)
        {
            if (i == index)
            {
                rgba[i] = pixel;
                depthNodes[i] = input.position.z;
                
            }
            else
            {
                rgba[i].r = redElements[slot];
                rgba[i].g = greenElements[slot];
                rgba[i].b = blueElements[slot];
                rgba[i].a = alphaElements[slot];
                depthNodes[i] = depthElements[slot];
                slot += 1;
            }
        }

        [unroll]
        for (slot = 1; slot < 5; ++slot)
        {
            float depth = depthNodes[slot] - depthNodes[slot - 1];
            if (depth < minDepth)
            {
                minDepth = depth;
                index = slot - 1;
            }
        }

        slot = 0;
        [unroll]
        for (uint i = 0; i < 4; ++i)
        {
            if (i != index)
            {
                
                redElements[i] = rgba[slot].r;
                greenElements[i] = rgba[slot].g;
                blueElements[i] = rgba[slot].b;
                alphaElements[i] = rgba[slot].a;
                depthElements[i] = depthNodes[slot];
            }
            else
            {
                float3 premul = float3(0.f, 0.0f, 0.f);
                float4 front = rgba[slot];
                float4 back = rgba[slot + 1];
                float alpha = front.a + (1.f - front.a) * back.a;
                if (alpha > 0.f)
                {
                    premul = front.rgb * front.a + (1.f - front.a) * back.rgb * back.a;
                    premul = premul / alpha;
                }
                
                redElements[i] = premul.r;
                greenElements[i] = premul.g;
                blueElements[i] = premul.b;
                alphaElements[i] = alpha;
                depthElements[i] = depthNodes[slot];
                slot += 1;
            }
            
            slot += 1;
        }
    }
    else
    {
        uint index = nodeCount;
        float4 depthList = aoitDepth[input.position.xy];
        for (uint i = 0; i < nodeCount; ++i)
        {
            if (input.position.z >= depthList[i])
                continue;

            index = i;
            break;
        }

        [unroll]
        for (int slot = 3; slot > 0; --slot)
        {
            if (slot <= int(nodeCount) && slot > int(index))
            {
                redElements[slot] = redElements[slot - 1];
                greenElements[slot] = greenElements[slot - 1];
                blueElements[slot] = blueElements[slot - 1];
                alphaElements[slot] = alphaElements[slot - 1];
                depthElements[slot] = depthElements[slot - 1];
            }
        }
        
        [unroll]
        for (uint slot = 0; slot < 4; ++slot)
        {
            if (slot == index)
            {
                redElements[slot] = pixel.r;
                greenElements[slot] = pixel.g;
                blueElements[slot] = pixel.b;
                alphaElements[slot] = pixel.a;
                depthElements[slot] = input.position.z;
            }
        }

        nodeCount += 1;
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
    uint nodeCount = nodeCountTexture[int2(position.xy)];

    if (nodeCount == 0)
        discard;
    
    float4 redElements = redTexture[int2(position.xy)];
    float4 blueElements = blueTexture[int2(position.xy)];
    float4 greenElements = greenTexture[int2(position.xy)];
    float4 alphaElements = alphaTexture[int2(position.xy)];
    float4 depthElements = depthTexture[int2(position.xy)];
    
    float3 color = float3(0.0f, 0.0f, 0.0f);
    float transmittance = 1.0f;

    for (uint i = 0; i < nodeCount; ++i)
    {
        float alpha = alphaElements[i];
        float3 nodeColor = float3(redElements[i], greenElements[i], blueElements[i]);

        color += transmittance * alpha * nodeColor;
        transmittance *= 1.0f - alpha;
    }

    return float4(color, 1.0f - transmittance);
}

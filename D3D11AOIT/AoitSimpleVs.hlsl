float4 main( uint id : SV_VertexID) : SV_POSITION
{
    const float2 positions[3] =
    {
        float2(-1.0f, 1.0f), // 화면 왼쪽 위
        float2(3.0f, 1.0f), // 화면 오른쪽 바깥
        float2(-1.0f, -3.0f) // 화면 아래쪽 바깥
    };
    
    return float4(positions[id], 0.0f, 1.0f);
}

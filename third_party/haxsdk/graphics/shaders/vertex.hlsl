
cbuffer vertexBuffer : register(b0)
{
    float4x4 ProjectionMatrix;
};

struct VS_INPUT      
{
    float4 params14 : PARAMS0;
    float4 params58 : PARAMS1;
    float4 params912 : PARAMS2;
    float param13 : PARAM0;
    float param14 : PARAM1;

    float4 color1 : COLOR0;
    float4 color2 : COLOR1;

    float2 sincos: SINCOS0;
    uint type : TYPE0;
};

struct VS_OUTPUT
{
    float4 pos : SV_POSITION;

    float4 params14 : PARAMS0;
    float4 params58 : PARAMS1;
    float4 params912 : PARAMS2;
    float param13 : PARAM0;
    float param14 : PARAM1;

    float4 color1 : COLOR0;
    float4 color2 : COLOR1;

    float2 pixPos : TEXCOORD0;
    float2 sincos: SINCOS0;
    uint type : TYPE0;
};

float2 rotate(float2 p, float2 c, float2 sc)
{
    float2 d = p - c;
    return c + float2(
        d.x * sc.y + d.y * sc.x,
       -d.x * sc.x + d.y * sc.y
    );
}

float2 calcEllipse(VS_INPUT input, uint vertId)
{
    float2 center = input.params14.xy;
    float2 r = input.params14.zw + 1.0;

    float2 tl = rotate(center - r, center, input.sincos);
    float2 tr = rotate(float2(center.x + r.x, center.y - r.y), center, input.sincos);
    float2 br = rotate(center + r, center, input.sincos);
    float2 bl = rotate(float2(center.x - r.x, center.y + r.y), center, input.sincos);

    float2 rotated[6] = { tl, tr, bl, bl, tr, br };
    return rotated[vertId];
}

float2 calcRect(VS_INPUT input, uint vertId)
{
    float2 tl = input.params14.xy - 1.0;
    float2 br = input.params14.zw + 1.0;

    float2 center = (tl + br) * 0.5;
    float2 tr = rotate(float2(br.x, tl.y), center, input.sincos);
    float2 bl = rotate(float2(tl.x, br.y), center, input.sincos);
    tl = rotate(tl, center, input.sincos);
    br = rotate(br, center, input.sincos);

    float2 rotated[6] = { tl, tr, bl, bl, tr, br };
    return rotated[vertId];
}

float2 calcGlyphRect(VS_INPUT input, uint vertId)
{
    float2 tl = input.params14.xy;
    float2 br = input.params14.zw;

    float2 center = (tl + br) * 0.5;
    float2 tr = rotate(float2(br.x, tl.y), center, input.sincos);
    float2 bl = rotate(float2(tl.x, br.y), center, input.sincos);
    tl = rotate(tl, center, input.sincos);
    br = rotate(br, center, input.sincos);

    float2 rotated[6] = { tl, tr, bl, bl, tr, br };
    return rotated[vertId];
}

float2 calcTriangle(VS_INPUT input, uint vertId)
{
    float2 a = input.params14.xy;
    float2 b = input.params14.zw;
    float2 c = input.params58.xy;
    float th = input.params58.z; 
    float padding = th + 2.0;

    float2 center = (a + b + c) / 3.0;
    a = rotate(a, center, input.sincos);
    b = rotate(b, center, input.sincos);
    c = rotate(c, center, input.sincos);

    float2 p[3] = { a, b, c };
    float2 current = p[vertId];
    
    float2 prev = p[(vertId + 2) % 3];
    float2 next = p[(vertId + 1) % 3];
    
    float2 dir1 = normalize(current - prev);
    float2 dir2 = normalize(current - next);
    
    float2 outDir = normalize(dir1 + dir2);
    
    float cosA = dot(dir1, dir2);
    float sinA = sqrt(max(0.0, 1.0 - cosA * cosA));
    float expandDist = padding / max(0.1, sinA); 

    return current + outDir * expandDist;
}

float2 calcLine(VS_INPUT input, uint vertId)
{
    float2 a = input.params14.xy;
    float2 b = input.params14.zw;
    float th = input.params58.x;

    float2 center = (a + b) / 2.0;
    a = rotate(a, center, input.sincos);
    b = rotate(b, center, input.sincos);

    float2 dir = normalize(b - a);
    float2 normal = float2(-dir.y, dir.x) * ((th + 1.0) / 2.0);

    float2 tl = a - normal;
    float2 bl = a + normal;
    float2 tr = b - normal;
    float2 br = b + normal;

    float2 rotated[6] = { tl, tr, bl, bl, tr, br };
    return rotated[vertId];
}

VS_OUTPUT main(VS_INPUT input, uint vertId : SV_VertexID)
{
    input.sincos.x = -input.sincos.x;

    VS_OUTPUT output;

    switch (input.type)
    {
        case 0: output.pos = float4(0.0f, 0.0f, 0.0f, 1.0f); break;
        case 1: output.pixPos = calcEllipse(input, vertId); break;
        case 7:
        {
            float2 vert_to_uv[6] = { {0,0}, {1,0}, {0,1}, {0,1}, {1,0}, {1,1} };
    
            float2 uvMin = input.params58.xy;
            float2 uvMax = input.params58.zw;
    
            input.params58.xy = lerp(uvMin, uvMax, vert_to_uv[vertId]);
            output.pixPos = calcGlyphRect(input, vertId);
            break;
        }
        case 6:
        {
            float2 vert_to_uv[6] = { {0,0}, {1,0}, {0,1}, {0,1}, {1,0}, {1,1} };
    
            float2 uvMin = input.params58.xy;
            float2 uvMax = input.params58.zw;
    
            input.params58.xy = lerp(uvMin, uvMax, vert_to_uv[vertId]);
            input.params14.xy += 2.0;
            input.params14.zw -= 2.0;
            output.pixPos = calcRect(input, vertId);
            break;
        }
        case 5:
        {
            float2 vert_to_uv[6] = { {0,0}, {1,0}, {0,1}, {0,1}, {1,0}, {1,1} };
    
            float2 uvMin = input.params58.xy;
            float2 uvMax = input.params58.zw;
    
            input.params58.xy = lerp(uvMin, uvMax, vert_to_uv[vertId]);
            input.params14.xy += 2.0;
            input.params14.zw -= 2.0;
            output.pixPos = calcRect(input, vertId);
            break;
        }
        case 8:
        case 2:
            float2 a = input.params14.xy; float2 b = input.params14.zw;
            input.params14.xy = min(a,b); input.params14.zw = max(a,b);
            output.pixPos = calcRect(input, vertId); break;
        case 3: output.pixPos = calcTriangle(input, vertId); break;
        case 4: output.pixPos = calcLine(input, vertId); break;
    }

    output.params14 = input.params14;
    output.params58 = input.params58;
    output.params912 = input.params912;
    output.param13 = input.param13;
    output.param14 = input.param14;
    output.color1 = input.color1;
    output.color2 = input.color2;
    output.sincos = input.sincos;
    output.type = input.type;
    output.pos = mul(ProjectionMatrix, float4(output.pixPos, 0.f, 1.f));

    return output;
}
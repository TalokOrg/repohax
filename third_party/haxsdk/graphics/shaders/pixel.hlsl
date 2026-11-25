struct PS_INPUT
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
    float2 sincos: SINCOS;
    uint type : TYPE0;
};

float2 fastMap(float2 p, float2 center, float2 sincos) 
{
    float2 d = p - center;
    return center + float2(
        d.x * sincos.y + d.y * sincos.x,
       -d.x * sincos.x + d.y * sincos.y
    );
}

float sdEllipse(float2 p, float2 center, float2 r)
{
    float2 q = p - center;
    float k1 = length(q / r);
    float k2 = length(q / (r * r));
    return (k1 - 1.0) * k1 / k2;
}

float4 shaderEllipse(PS_INPUT input)
{
    float2 p      = input.pixPos;
    float2 center = input.params14.xy;
    float2 r      = input.params14.zw;
    float  th     = input.params58.x;

    float2 pRot = fastMap(p, center, input.sincos);

    float d  = sdEllipse(pRot, center, r);
    float aa = fwidth(p) * 0.7;

    float s_d = abs(d + th * 0.5f) - th * 0.5f;
    float s_mask = smoothstep(aa, -aa, s_d) * step(0.0001f, th);
    
    float f_mask = smoothstep(aa, -aa, d);
    f_mask = saturate(f_mask - s_mask);

    float4 fill = float4(input.color1.rgb * input.color1.a * f_mask, input.color1.a * f_mask);
    float4 stroke = float4(input.color2.rgb * input.color2.a * s_mask, input.color2.a * s_mask);

    return stroke + fill;
}

float sdRect(float2 p, float2 a, float2 b, float4 r)
{
    float2 halfSize = (b - a) * 0.5;
    float2 center = a + halfSize;
    p -= center;

    float2 s = step(0.0, p);
    float rad = lerp(lerp(r.x, r.y, s.x), lerp(r.w, r.z, s.x), s.y);

    float2 d = abs(p) - halfSize + rad;
    return min(max(d.x, d.y), 0.0) + length(max(d, 0.0)) - rad;
}

float4 shaderRect(PS_INPUT input)
{
    float2 p = input.pixPos;
    float2 a = input.params14.xy;
    float2 b = input.params14.zw;
    float4 r = input.params58;
    float4 th = input.params912.x;

    float2 halfSize = abs(b - a) * 0.5;
    float2 center   = a + halfSize;
    float2 pRot     = fastMap(p, center, input.sincos);

    float d  = sdRect(pRot, a, b, r);
    float aa = fwidth(p) * 0.5;

    float s_d = abs(d + th * 0.5) - th * 0.5;
    float s_mask = smoothstep(aa, -aa, s_d) * step(0.0001, th);
    
    float f_mask = smoothstep(aa, -aa, d);
    f_mask = saturate(f_mask - s_mask); 

    float4 fill = float4(input.color1.rgb * input.color1.a * f_mask, input.color1.a * f_mask);
    float4 stroke = float4(input.color2.rgb * input.color2.a * s_mask, input.color2.a * s_mask);

    return stroke + fill;
}

float sdTriangle(float2 p, float2 a, float2 b, float2 c)
{
    float2 e0 = b-a, e1 = c-b, e2 = a-c;
    float2 v0 = p -a, v1 = p -b, v2 = p -c;
    float2 pq0 = v0 - e0*clamp( dot(v0,e0)/dot(e0,e0), 0.0, 1.0 );
    float2 pq1 = v1 - e1*clamp( dot(v1,e1)/dot(e1,e1), 0.0, 1.0 );
    float2 pq2 = v2 - e2*clamp( dot(v2,e2)/dot(e2,e2), 0.0, 1.0 );
    float s = sign( e0.x*e2.y - e0.y*e2.x );
    float2 d = min(min(float2(dot(pq0,pq0), s*(v0.x*e0.y-v0.y*e0.x)),
                     float2(dot(pq1,pq1), s*(v1.x*e1.y-v1.y*e1.x))),
                     float2(dot(pq2,pq2), s*(v2.x*e2.y-v2.y*e2.x)));
    return -sqrt(d.x)*sign(d.y);
}

float4 shaderTriangle(PS_INPUT input)
{
    float2 p  = input.pixPos;
    float2 a  = input.params14.xy;
    float2 b  = input.params14.zw;
    float2 c  = input.params58.xy;
    float th  = input.params58.z;

    float2 center = (a + b + c) / 3.0f;
    float2 pRot   = fastMap(p, center, input.sincos);

    float d  = sdTriangle(pRot, a, b, c);
    float aa = fwidth(p) * 0.5;

    float s_d = abs(d + th * 0.5f) - th * 0.5f;
    float s_mask = smoothstep(aa, -aa, s_d) * step(0.0001f, th);
    
    float f_mask = smoothstep(aa, -aa, d);
    f_mask = saturate(f_mask - s_mask);

    float4 fill = float4(input.color1.rgb * input.color1.a * f_mask, input.color1.a * f_mask);
    float4 stroke = float4(input.color2.rgb * input.color2.a * s_mask, input.color2.a * s_mask);

    return stroke + fill;
}

float sdSegment(float2 p, float2 a, float2 b)
{
    float2 pa = p - a;
    float2 ba = b - a;
    float h = saturate(dot(pa, ba) / dot(ba, ba));
    return length(pa - ba * h);
}

float4 shaderLine(PS_INPUT input)
{
    float2 p = input.pixPos;

    float2 a  = input.params14.xy;
    float2 b  = input.params14.zw;
    float  th = input.params58.x;

    float4 fillColor = input.color1;

    float2 center = (a + b) * 0.5;
    float2 pRot   = fastMap(p, center, input.sincos);

    float d = sdSegment(pRot, a, b) - th * 0.5;

    float aa = fwidth(p) * 0.5;

    float coverage = smoothstep(aa, -aa, d);

    float4 finalColor = fillColor;
    finalColor.a *= coverage;
    finalColor.rgb *= finalColor.a;

    return finalColor;
}

sampler fontSampler : register(s0);
sampler imgSampler : register(s1);
Texture2D texture0 : register(t0);
Texture2D atlasTexture : register(t1);
float4 shaderImage(PS_INPUT input)
{
    float2 p = input.pixPos;
    float2 a = input.params14.xy - float2(1, 1);
    float2 b = input.params14.zw + float2(1, 1);

    float r = input.params912.x;
    float4 r4 = float4(r, r, r, r);

    float2 correctedUV = input.params58.xy;

    float4 src = texture0.Sample(fontSampler, correctedUV);
    
    float2 halfSize = abs(b - a) * 0.5;
    float2 center = a + halfSize;
    float2 pRot = fastMap(p, center, input.sincos);
    
    float d = sdRect(pRot, a, b, r);
    float aa = fwidth(p) * 0.5;

    float mask = smoothstep(aa, -aa, d);
    
    float4 finalColor = src * input.color1;
    finalColor.a *= mask;
    
    finalColor.rgb *= finalColor.a; 

    return finalColor;
}

float4 shaderGlyph(PS_INPUT input) 
{
    float2 uv = input.params58.xy;
    float a = atlasTexture.Sample(fontSampler, uv).r;

    float4 col = input.color1;
    col.a *= a;
    col.rgb *= col.a;
    return col;
}

#define NUM_POINTS 20

float4 shaderLogo(PS_INPUT input) 
{
    float2 p = input.pixPos;
    float2 a = input.params14.xy;
    float2 b = input.params14.zw;
    float4 fillColor = input.color1;

    float2 scale = float2((b.x - a.x) / 41.0f, (b.y - a.y) / 23.0f);
    float2 localPos = (p - a) / scale;

    const float2 v[NUM_POINTS] = {
        float2(7.0f, 0.0f),   float2(0.0f, 6.0f),   float2(0.0f, 11.0f),  float2(6.0f, 11.0f), 
        float2(6.0f, 19.0f),  float2(10.0f, 23.0f), float2(23.0f, 23.0f), float2(28.0f, 18.0f), 
        float2(32.0f, 23.0f), float2(41.0f, 23.0f), float2(32.0f, 14.0f), float2(41.0f, 5.0f), 
        float2(31.0f, 5.0f),  float2(19.0f, 17.0f), float2(13.0f, 17.0f), float2(13.0f, 11.0f), 
        float2(21.0f, 11.0f), float2(21.0f, 5.0f),  float2(13.0f, 5.0f),  float2(13.0f, 0.0f)
    };

    float d = dot(localPos - v[0], localPos - v[0]);
    float s = 1.0f;
    
    [unroll]
    for (int i = 0, j = NUM_POINTS - 1; i < NUM_POINTS; j = i, i++)
    {
        float2 e = v[j] - v[i];
        float2 w = localPos - v[i];
        float2 edgeB = w - e * clamp(dot(w, e) / dot(e, e), 0.0f, 1.0f);
        
        d = min(d, dot(edgeB, edgeB));
        
        bool3 c = bool3(localPos.y >= v[i].y, localPos.y < v[j].y, e.x * w.y > e.y * w.x);
        if (all(c) || all(!c)) 
        {
            s *= -1.0f;
        }
    }
    
    float distance = s * sqrt(d);
    float aa = fwidth(distance) * 0.5f;
    float coverage = smoothstep(aa, -aa, distance);

    if (p.x < a.x || p.x > b.x || p.y < a.y || p.y > b.y)
    {
        coverage = 0.0f;
    }

    float4 finalColor = fillColor;
    finalColor.a *= coverage;
    finalColor.rgb *= finalColor.a;

    return finalColor;
}

float4 main(PS_INPUT input) : SV_Target
{    
    input.sincos.x = -input.sincos.x;
    switch (input.type)
    {
        case 1: return shaderEllipse(input);
        case 2: return shaderRect(input);
        case 3: return shaderTriangle(input);
        case 4: return shaderLine(input);
        case 5: return shaderImage(input);
        case 7: return shaderGlyph(input);
        case 8: return shaderLogo(input);
    }
    return float4(0,0,0,0);
}
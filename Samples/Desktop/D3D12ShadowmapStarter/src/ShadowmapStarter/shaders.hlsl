cbuffer SceneConstants : register(b0)
{
    float4x4 gViewProj;
    float4x4 gLightViewProj;
    float4 gLightDirAndBias;
    float4 gAmbientAndStrength;
    float4 gShadowTexelSizeAndPadding;
};

Texture2D<float> gShadowMap : register(t0);
SamplerState gShadowSampler : register(s0);

struct VSInput
{
    float3 position : POSITION;
    float3 normal : NORMAL;
};

struct VSSceneOutput
{
    float4 position : SV_POSITION;
    float3 normal : NORMAL;
    float4 shadowPos : TEXCOORD0;
};

float ComputeShadowFactor(float4 shadowPos)
{
    float3 proj = shadowPos.xyz / shadowPos.w;
    float2 uv = float2(proj.x * 0.5f + 0.5f, -proj.y * 0.5f + 0.5f);
    float depth = proj.z;

    if (depth <= 0.0f || depth >= 1.0f)
    {
        return 1.0f;
    }

    if (uv.x <= 0.0f || uv.x >= 1.0f || uv.y <= 0.0f || uv.y >= 1.0f)
    {
        return 1.0f;
    }

    float2 texelSize = gShadowTexelSizeAndPadding.xy;
    float bias = gLightDirAndBias.w;
    float litCount = 0.0f;

    [unroll]
    for (int y = -1; y <= 1; ++y)
    {
        [unroll]
        for (int x = -1; x <= 1; ++x)
        {
            float2 sampleUv = uv + float2((float)x, (float)y) * texelSize;
            float shadowDepth = gShadowMap.SampleLevel(gShadowSampler, sampleUv, 0).r;
            litCount += (depth - bias <= shadowDepth) ? 1.0f : 0.0f;
        }
    }

    return litCount / 9.0f;
}

VSSceneOutput VSSceneMain(VSInput input)
{
    VSSceneOutput output;
    float4 worldPos = float4(input.position, 1.0f);
    output.position = mul(worldPos, gViewProj);
    output.normal = input.normal;
    output.shadowPos = mul(worldPos, gLightViewProj);
    return output;
}

float4 PSSceneMain(VSSceneOutput input) : SV_TARGET
{
    float3 normal = normalize(input.normal);
    float3 lightDir = normalize(-gLightDirAndBias.xyz);
    float ndl = saturate(dot(normal, lightDir));

    float shadow = ComputeShadowFactor(input.shadowPos);
    float3 ambient = gAmbientAndStrength.xyz;
    float diffuseStrength = gAmbientAndStrength.w;
    float3 baseColor = float3(0.80f, 0.77f, 0.70f);
    float3 color = baseColor * (ambient + ndl * diffuseStrength * shadow);

    return float4(color, 1.0f);
}

float4 VSShadowMain(VSInput input) : SV_POSITION
{
    return mul(float4(input.position, 1.0f), gLightViewProj);
}

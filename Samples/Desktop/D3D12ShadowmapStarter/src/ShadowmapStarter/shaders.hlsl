cbuffer SceneConstants : register(b0)
{
    float4x4 gViewProj;
    float4x4 gLightViewProj;
    float4 gLightDirAndBias;
    float4 gAmbientAndStrength;
    float4 gShadowTexelSizeAndPadding;
    float4 gMaterialBaseColor;
    float4 gShadowControl;
    float4 gDepthPreviewControl;
    float4 gScreenAndPadding;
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

static const int kMaxPcfRadius = 4;
static const float kPreviewMarginPixels = 12.0f;
static const float kEpsilon = 1e-4f;

float2 ToShadowUv(float4 shadowPos)
{
    float3 proj = shadowPos.xyz / shadowPos.w;
    return float2(proj.x * 0.5f + 0.5f, -proj.y * 0.5f + 0.5f);
}

float SampleShadowDepth(float2 uv)
{
    return gShadowMap.SampleLevel(gShadowSampler, uv, 0).r;
}

float ComputeDepthVisualization(float depth)
{
    float depthMin = gDepthPreviewControl.x;
    float depthMax = gDepthPreviewControl.y;
    float range = max(depthMax - depthMin, kEpsilon);
    return saturate((depth - depthMin) / range);
}

float ComputeShadowFactor(float4 shadowPos)
{
    float3 proj = shadowPos.xyz / shadowPos.w;
    float2 uv = ToShadowUv(shadowPos);
    float depth = proj.z;

    if (depth <= 0.0f || depth >= 1.0f)
    {
        return 1.0f;
    }

    if (uv.x <= 0.0f || uv.x >= 1.0f || uv.y <= 0.0f || uv.y >= 1.0f)
    {
        return 1.0f;
    }

    int pcfRadius = clamp((int)gShadowControl.z, 0, kMaxPcfRadius);
    float2 texelSize = gShadowTexelSizeAndPadding.xy;
    float bias = gLightDirAndBias.w;
    float litCount = 0.0f;
    float totalSamples = 0.0f;

    [loop]
    for (int y = -kMaxPcfRadius; y <= kMaxPcfRadius; ++y)
    {
        [loop]
        for (int x = -kMaxPcfRadius; x <= kMaxPcfRadius; ++x)
        {
            if (abs(x) > pcfRadius || abs(y) > pcfRadius)
            {
                continue;
            }

            float2 sampleUv = uv + float2((float)x, (float)y) * texelSize;
            float shadowDepth = SampleShadowDepth(sampleUv);
            litCount += (depth - bias <= shadowDepth) ? 1.0f : 0.0f;
            totalSamples += 1.0f;
        }
    }

    return litCount / max(totalSamples, 1.0f);
}

float4 DrawShadowPreview(float2 pixelCoord)
{
    float previewScale = saturate(gDepthPreviewControl.w);
    float previewSize = previewScale * min(gScreenAndPadding.x, gScreenAndPadding.y);
    float2 previewOrigin = float2(gScreenAndPadding.x - previewSize - kPreviewMarginPixels, kPreviewMarginPixels);
    float2 previewMax = previewOrigin + float2(previewSize, previewSize);

    if (pixelCoord.x < previewOrigin.x || pixelCoord.x > previewMax.x ||
        pixelCoord.y < previewOrigin.y || pixelCoord.y > previewMax.y)
    {
        return float4(-1.0f, -1.0f, -1.0f, -1.0f);
    }

    float2 localUv = (pixelCoord - previewOrigin) / previewSize;
    float shadowDepth = SampleShadowDepth(localUv);
    float depthVis = ComputeDepthVisualization(shadowDepth);

    float border = 0.005f;
    if (localUv.x < border || localUv.x > 1.0f - border || localUv.y < border || localUv.y > 1.0f - border)
    {
        return float4(1.0f, 0.8f, 0.2f, 1.0f);
    }

    return float4(depthVis, depthVis, depthVis, 1.0f);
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
    if (gDepthPreviewControl.z > 0.5f)
    {
        float4 previewColor = DrawShadowPreview(input.position.xy);
        if (previewColor.a >= 0.0f)
        {
            return previewColor;
        }
    }

    float3 normal = normalize(input.normal);
    float3 lightDir = normalize(-gLightDirAndBias.xyz);
    float ndl = saturate(dot(normal, lightDir));

    float shadow = ComputeShadowFactor(input.shadowPos);
    if (gShadowControl.x < 0.5f)
    {
        shadow = 1.0f;
    }

    float shadowStrength = gShadowControl.y;
    float shadedShadow = lerp(1.0f, shadow, shadowStrength);
    float3 color = gMaterialBaseColor.rgb * (gAmbientAndStrength.rgb + ndl * gAmbientAndStrength.w * shadedShadow);

    int debugMode = (int)gShadowControl.w;
    if (debugMode == 1)
    {
        return float4(shadow, shadow, shadow, 1.0f);
    }
    if (debugMode == 2)
    {
        float2 uv = ToShadowUv(input.shadowPos);
        float depth = SampleShadowDepth(uv);
        float depthVis = ComputeDepthVisualization(depth);
        return float4(depthVis, depthVis, depthVis, 1.0f);
    }

    return float4(color, 1.0f);
}

float4 VSShadowMain(VSInput input) : SV_POSITION
{
    return mul(float4(input.position, 1.0f), gLightViewProj);
}

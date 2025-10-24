// SPDX-License-Identifier: Apache-2.0
// Simple struct to store the BRDF lighting properties.
struct Properties
{
    int width;
    int height;
    float ttime;
};

float Hash(float2 p)
{
    return frac(sin(dot(p, float2(127.1, 311.7))) * 43758.5453123);
}

float Noise(float2 p)
{
    float2 i = floor(p);
    float2 f = frac(p);

    float a = Hash(i);
    float b = Hash(i + float2(1.0, 0.0));
    float c = Hash(i + float2(0.0, 1.0));
    float d = Hash(i + float2(1.0, 1.0));

    float2 u = f * f * (3.0 - 2.0 * f); // smooth interpolation

    return lerp(lerp(a, b, u.x),
                lerp(c, d, u.x),
                u.y);
}

[Differentiable]
float4 sample_result(in float4 inputRandSample, inout float4 storedFactor)
{
    return inputRandSample - storedFactor;
}


float4 compute_loss_gradient(float4 result, float4 ref_jeep_texture)
{
    return result - ref_jeep_texture;
}

// 简单的图像渲染着色器
[shader("compute")]
[numthreads(32, 32, 1)]
void main(int3 pixelCoord : SV_DispatchThreadID, uniform Properties properties,
    Texture2D rand_texture,
    Texture2D jeep_texture,
    SamplerState samplerState, RWTexture2D<float4> outputTexture,
    RWTexture2D<float4> stored_factor)
{
    // 获取UV坐标 (0,0) 到 (1,1)
    float2 uv = pixelCoord.xy / float2(properties.width, properties.height);
    float4 rand_sample = rand_texture.Load(int3(pixelCoord.xy, 0));
    // float4 rand_sample = Noise(uv*100.0).rrrr;
    rand_sample.a = 1.0;
    float4 storedFactor = stored_factor.Load(pixelCoord.xy);
    float4 last_result = outputTexture.Load(pixelCoord.xy);

    DifferentialPair<float4> rand_sample_input = diffPair(rand_sample);
    DifferentialPair<float4> stored_factor_input = diffPair(storedFactor);

    float4 result = sample_result(rand_sample, storedFactor);
    float4 target = jeep_texture.SampleLevel(samplerState, uv, 0);

    // 计算loss梯度 (L2 loss的梯度)
    float4 loss_grad = compute_loss_gradient(result, target);

    bwd_diff(sample_result)(rand_sample_input, stored_factor_input, loss_grad);

    // 更新stored_factor
    float4 new_stored_factor = storedFactor - stored_factor_input.d * 0.02;

    // 输出当前结果（不是梯度）
    outputTexture[pixelCoord.xy] = float4(result.rgb, 1.0);
    stored_factor[pixelCoord.xy] = float4(new_stored_factor.rgb, 1.0);

    return;
}

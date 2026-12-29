// DLSS 5 neural rendering's own passes (`crate::dlss::nr`), compiled on demand
// like the sharpener's (`cs_5_1`).
//
// The model is shown an 8-bit, display-encoded picture at its working size:
// the "proxy". The encode pass makes it from the title's picture: an SDR
// picture as it is (or smaller), an HDR10 picture (PQ, BT.2020) brought to
// linear BT.709 relative to the paper white and pressed into [0, 1) by one
// hue-keeping scalar (x / sqrt(x^2 + 1) on the peak channel: midtones stay
// nearly as they are, the paper white lands at 0.71, nothing clips).
//
// The resolve pass lays the model's answer on the title's picture at its
// own size, per channel, in linear light:
//
//     result = (original + K) * (given + K) / (shown + K) - K
//
// with `shown` what the model was shown and `given` what it gave (both
// enlarged where it worked smaller). Where the picture is what the model
// was shown, that is the model's own answer; where the picture is finer
// (the model worked smaller) or brighter (an HDR highlight the proxy
// pressed down), the model's change is carried over as a ratio, which an
// 8-bit step of the proxy cannot blow up. Near black it is the change
// itself.

cbuffer Params : register(b0) {
    uint g_mode;       // 0 encode, 1 resolve, 2 mfg enhance
    uint g_hdr;        // the picture is HDR10: PQ over BT.2020
    uint g_src_srgb;   // the picture's view decodes sRGB itself
    uint g_same_size;  // the model works at the picture's size
    uint g_src_w;
    uint g_src_h;
    uint g_work_w;
    uint g_work_h;
    float g_white;     // HDR10: the nits that are 1.0 (paper white)
    float g_max_ratio; // HDR10: the most a pixel's light is raised
    float g_mix;       // strength / blend (0.2 .. 3.0)
    float g_detail;    // local structure / micro-contrast (0.0 .. 3.0)
    float g_local_tone;// local contrast / tone pop (0.0 .. 3.0)
    uint g_style;      // 0 standard, 1 natural, 2 cinematic
    uint g_passes;     // 1..3
    float g_pad1;
};

Texture2D<float4> g_src : register(t0);   // the title's picture
Texture2D<float4> g_proxy : register(t1); // resolve: what the model was shown
Texture2D<float4> g_model : register(t2); // resolve: what the model gave
RWTexture2D<float4> g_dst : register(u0); // encode: the proxy. resolve: the picture
SamplerState g_linear : register(s0);

static const float3 LUMA = float3(0.2126, 0.7152, 0.0722);

// Where the resolve goes from a change (below) to a ratio (above), in
// linear light with white (SDR) or the paper white (HDR10) at 1.
static const float K = 0.05;

float3 finite_or_zero(float3 v) {
    return float3(isfinite(v.x) ? v.x : 0.0, isfinite(v.y) ? v.y : 0.0, isfinite(v.z) ? v.z : 0.0);
}

float3 bt2020_to_bt709(float3 c) {
    return float3(
        dot(c, float3(1.6604910, -0.5876411, -0.0728499)),
        dot(c, float3(-0.1245505, 1.1328999, -0.0083494)),
        dot(c, float3(-0.0181508, -0.1005789, 1.1187297)));
}

float3 bt709_to_bt2020(float3 c) {
    return float3(
        dot(c, float3(0.6274040, 0.3292820, 0.0433136)),
        dot(c, float3(0.0690970, 0.9195400, 0.0113612)),
        dot(c, float3(0.0163916, 0.0880132, 0.8955950)));
}

// The picture's value as linear light: SDR in [0, 1], HDR10 in BT.709
// with the paper white at 1 (below zero outside BT.709).
float3 decode(float3 c) {
    if (g_hdr != 0) {
        return finite_or_zero(bt2020_to_bt709(pq_to_nits(c)) / max(g_white, 1.0));
    }
    return g_src_srgb != 0 ? saturate(c) : srgb_to_linear(c);
}

// The inverse of `decode`, in what the picture stores.
float3 encode(float3 lin) {
    if (g_hdr != 0) {
        return nits_to_pq(max(bt709_to_bt2020(lin), 0.0) * max(g_white, 1.0));
    }
    return linear_to_srgb(lin);
}

// Linear light into the proxy's range: one scalar on the peak channel, so
// no hue moves and no channel clips.
float3 to_proxy(float3 lin) {
    lin = max(lin, 0.0);
    if (g_hdr == 0) {
        return saturate(lin);
    }
    float m = max(lin.r, max(lin.g, lin.b));
    return m > 1e-6 ? lin * rsqrt(m * m + 1.0) : lin;
}

float4 load_src(int2 at) {
    int2 q = clamp(at, int2(0, 0), int2((int)g_src_w - 1, (int)g_src_h - 1));
    return g_src.Load(int3(q, 0));
}

void encode_pass(uint2 tid) {
    if (tid.x >= g_work_w || tid.y >= g_work_h) {
        return;
    }
    // Four taps across the pixel's footprint in the picture, averaged in
    // the proxy's linear light; at the same size all four are the pixel.
    float2 span = float2((float)g_src_w / (float)g_work_w, (float)g_src_h / (float)g_work_h);
    float2 centre = (float2(tid) + 0.5) * span;
    float3 sum = float3(0.0, 0.0, 0.0);
    [unroll] for (int i = 0; i < 4; ++i) {
        float2 offset = float2((i & 1) != 0 ? 0.25 : -0.25, (i & 2) != 0 ? 0.25 : -0.25) * span;
        int2 at = int2(floor(centre + offset));
        sum += to_proxy(decode(load_src(at).rgb));
    }
    g_dst[tid] = float4(linear_to_srgb(sum * 0.25), 1.0);
}

void resolve_pass(uint2 tid) {
    if (tid.x >= g_src_w || tid.y >= g_src_h) {
        return;
    }
    float4 source = g_src.Load(int3(tid, 0));
    float3 original = decode(source.rgb);
    float3 shown;
    float3 given;
    if (g_same_size != 0) {
        shown = g_proxy.Load(int3(tid, 0)).rgb;
        given = g_model.Load(int3(tid, 0)).rgb;
    } else {
        float2 uv = (float2(tid) + 0.5) / float2(g_src_w, g_src_h);
        shown = g_proxy.SampleLevel(g_linear, uv, 0).rgb;
        given = g_model.SampleLevel(g_linear, uv, 0).rgb;
    }
    float3 before = max(original, 0.0);
    float3 result =
        (before + K) * (srgb_to_linear(given) + K) / (srgb_to_linear(shown) + K) - K;
    if (g_hdr != 0) {
        // Brightening is held to `g_max_ratio` of the pixel's light (plus
        // a floor): a highlight in a part the model brightened as a whole.
        float was = dot(before, LUMA);
        float now = dot(max(result, 0.0), LUMA);
        float most = was * g_max_ratio + 0.02;
        if (now > most) {
            result *= most / now;
        }
    }
    float mix_k = saturate(g_mix);
    if (mix_k < 1.0) {
        result = lerp(before, result, mix_k);
    }
    // Colour outside BT.709, which the proxy cannot hold, is kept as it was.
    result += min(original, 0.0);
    g_dst[tid] = float4(encode(finite_or_zero(result)), source.a);
}

void mfg_enhance_pass(uint2 tid) {
    if (tid.x >= g_src_w || tid.y >= g_src_h) {
        return;
    }
    int2 p = int2(tid);
    float4 source = g_src.Load(int3(p, 0));
    float3 orig = max(decode(source.rgb), 0.0);

    // Amostragem próxima (micro-estrutura / nitidez) e ampla (contraste local / profundidade)
    float3 n1 = max(decode(load_src(p + int2( 1,  0)).rgb), 0.0);
    float3 n2 = max(decode(load_src(p + int2(-1,  0)).rgb), 0.0);
    float3 n3 = max(decode(load_src(p + int2( 0,  1)).rgb), 0.0);
    float3 n4 = max(decode(load_src(p + int2( 0, -1)).rgb), 0.0);
    float3 near_avg = (n1 + n2 + n3 + n4) * 0.25;

    float3 w1 = max(decode(load_src(p + int2( 3,  3)).rgb), 0.0);
    float3 w2 = max(decode(load_src(p + int2(-3,  3)).rgb), 0.0);
    float3 w3 = max(decode(load_src(p + int2( 3, -3)).rgb), 0.0);
    float3 w4 = max(decode(load_src(p + int2(-3, -3)).rgb), 0.0);
    float3 wide_avg = (w1 + w2 + w3 + w4) * 0.25;

    // 1. Micro-estrutura e nitidez adaptativa sem halo excessivo
    float3 min_n = min(orig, min(min(n1, n2), min(n3, n4)));
    float3 max_n = max(orig, max(max(n1, n2), max(n3, n4)));
    float3 high = orig - near_avg;
    float detail_k = g_detail * (0.45 + 0.18 * (float)max(g_passes, 1u));
    float3 sharpened = clamp(orig + high * detail_k, min_n * 0.85, max_n * 1.15 + 0.02);

    // 2. Contraste tonal local (profundidade entre luz e sombra estilo MFG)
    float l_orig = dot(sharpened, LUMA);
    float l_wide = dot(wide_avg, LUMA);
    float local_diff = l_orig - l_wide;
    float tone_k = g_local_tone * 0.55;
    float l_boosted = max(l_orig + local_diff * tone_k, 0.0);
    float ratio = (l_orig > 1e-4) ? clamp(l_boosted / l_orig, 0.4, 2.2) : 1.0;
    float3 res = sharpened * ratio;

    // 3. Estilo (0 = Standard, 1 = Natural, 2 = Cinematic)
    float l_res = dot(res, LUMA);
    if (g_style == 0u) {
        // Standard: contraste moderado + vivacidade
        float3 curved = pow(max(res, 1e-5), 1.04) * 1.03;
        res = lerp(float3(l_res, l_res, l_res), curved, 1.14);
    } else if (g_style == 2u) {
        // Cinematic: sombras mais densas, luzes mais vivas e cor mais rica
        float3 curved = pow(max(res, 1e-5), 1.10) * 1.06;
        res = lerp(float3(l_res, l_res, l_res), curved, 1.24);
    } else {
        // Natural: leve realce de clareza mantendo cores originais
        res = lerp(float3(l_res, l_res, l_res), res, 1.06);
    }

    // 4. Força global (20% .. 300%)
    float strength_k = clamp(g_mix, 0.0, 3.0);
    res = max(lerp(orig, res, strength_k), 0.0);
    res += min(decode(source.rgb), 0.0);

    g_dst[tid] = float4(encode(finite_or_zero(res)), source.a);
}

[numthreads(8, 8, 1)]
void main(uint3 tid : SV_DispatchThreadID) {
    if (g_mode == 0) {
        encode_pass(tid.xy);
    } else if (g_mode == 1) {
        resolve_pass(tid.xy);
    } else {
        mfg_enhance_pass(tid.xy);
    }
}

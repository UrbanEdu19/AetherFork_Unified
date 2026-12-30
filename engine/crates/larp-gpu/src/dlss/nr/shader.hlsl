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
    float g_mix;       // strength / blend (0.2 .. 5.0)
    float g_detail;    // local structure / micro-contrast (0.0 .. 5.0)
    float g_local_tone;// local contrast / tone pop (0.0 .. 5.0)
    uint g_style;      // 0 standard, 1 natural, 2 cinematic
    uint g_passes;     // 1..3
    float g_contrast;  // curve contrast (0.5 .. 5.0)
    float g_vibrance;  // color vibrance (0.0 .. 5.0)
    float g_shadows;   // shadow depth / lift (0.0 .. 5.0)
    float g_clarity;   // midtone clarity / micro-depth (0.0 .. 5.0)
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
    float mix_k = clamp(g_mix, 0.0, 5.0);
    if (mix_k < 1.0) {
        result = lerp(before, result, mix_k);
    } else if (mix_k > 1.0) {
        // Escala de 100% a 500%: extrapola a diferenca neural com compressao suave nos realces.
        float3 delta = result - before;
        float boost = 1.0 + (mix_k - 1.0) * 0.72;
        result = max(before + delta * boost, 0.0);
        if (g_hdr == 0) {
            result = result / (1.0 + max(result - 1.0, 0.0) * 0.65);
        }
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
    float3 raw_lin = decode(source.rgb);
    float3 orig = max(raw_lin, 0.0);

    // Amostragem multi-escala AetherFork:
    // 1) Micro-vizinhanca 1px para textura fina e protecao anti-serrilhado em fios finos
    float3 n1 = max(decode(load_src(p + int2( 1,  0)).rgb), 0.0);
    float3 n2 = max(decode(load_src(p + int2(-1,  0)).rgb), 0.0);
    float3 n3 = max(decode(load_src(p + int2( 0,  1)).rgb), 0.0);
    float3 n4 = max(decode(load_src(p + int2( 0, -1)).rgb), 0.0);
    float3 near_avg = (n1 + n2 + n3 + n4) * 0.25;

    // 2) Anel medio (4px) + anel amplo (9px) para profundidade 3D e contraste local estilo MFG
    float3 m1 = max(decode(load_src(p + int2( 3,  3)).rgb), 0.0);
    float3 m2 = max(decode(load_src(p + int2(-3,  3)).rgb), 0.0);
    float3 m3 = max(decode(load_src(p + int2( 3, -3)).rgb), 0.0);
    float3 m4 = max(decode(load_src(p + int2(-3, -3)).rgb), 0.0);
    float3 mid_avg = (m1 + m2 + m3 + m4) * 0.25;

    float3 w1 = max(decode(load_src(p + int2( 8,  0)).rgb), 0.0);
    float3 w2 = max(decode(load_src(p + int2(-8,  0)).rgb), 0.0);
    float3 w3 = max(decode(load_src(p + int2( 0,  8)).rgb), 0.0);
    float3 w4 = max(decode(load_src(p + int2( 0, -8)).rgb), 0.0);
    float3 wide_avg = (w1 + w2 + w3 + w4) * 0.25;

    float3 local_ref = mid_avg * 0.62 + wide_avg * 0.38;

    // Protecao anti-halo / anti-serrilhado em fios e bordas de altissimo contraste
    float3 min_n = min(orig, min(min(n1, n2), min(n3, n4)));
    float3 max_n = max(orig, max(max(n1, n2), max(n3, n4)));
    float edge_span = dot(max_n - min_n, LUMA);
    float edge_damp = 1.0 / (1.0 + edge_span * 14.0);

    // 1. Nitidez de micro-textura e detalhes de superficie
    float3 high = orig - near_avg;
    float pass_gain = 0.85 + 0.20 * (float)max(g_passes, 1u);
    float detail_k = (0.35 + g_detail * 0.75) * pass_gain * lerp(0.45, 1.0, edge_damp);
    float3 sharpened = clamp(orig + high * detail_k, min_n * 0.75, max_n * 1.25 + 0.03);

    // 2. Contraste tonal local (profundidade entre objetos, arvores, nuvens e asfalto)
    float l_orig = dot(sharpened, LUMA);
    float l_local = dot(local_ref, LUMA);
    float local_diff = l_orig - l_local;
    float base_tone = (g_style == 2u) ? 0.48 : (g_style == 0u ? 0.34 : 0.28);
    float tone_k = (base_tone + g_local_tone * 0.60) * pass_gain;
    // Suaviza sombras muito escuras para manter detalhes sem esmagar o preto
    float shadow_guard = smoothstep(0.0, 0.06, l_orig);
    float l_boosted = max(l_orig + local_diff * tone_k * lerp(0.45, 1.0, shadow_guard), 0.0);
    float ratio = (l_orig > 1e-4) ? clamp(l_boosted / l_orig, 0.55, 1.95) : 1.0;
    float3 res = sharpened * ratio;

    float contrast_k = clamp(g_contrast, 0.25, 5.0);
    float vibrance_k = clamp(g_vibrance, 0.0, 5.0);
    float shadows_k = clamp(g_shadows, 0.0, 5.0);
    float clarity_k = clamp(g_clarity, 0.0, 5.0);

    // 3. Curva de estilo neural + contraste + profundidade de sombras + vibrance controlada
    float l_res = dot(res, LUMA);
    // Clareza de medios-tons (separa vegetacao, fios e fachadas sem aumentar serrilhado)
    if (clarity_k > 1.001 || clarity_k < 0.999) {
        float mid_mask = smoothstep(0.05, 0.28, l_res) * (1.0 - smoothstep(0.58, 0.92, l_res));
        float3 mid_detail = res - local_ref;
        res = max(res + mid_detail * ((clarity_k - 1.0) * 0.26 * mid_mask), 0.0);
        l_res = dot(res, LUMA);
    }
    // Profundidade de sombras: acima de 100% recupera detalhes nas sombras; abaixo de 100% aprofunda o preto
    if (shadows_k > 1.001 || shadows_k < 0.999) {
        float shadow_zone = pow(saturate(1.0 - l_res * 2.4), 1.6);
        float shadow_scale = 1.0 + (shadows_k - 1.0) * 0.22 * shadow_zone;
        res = max(res * max(shadow_scale, 0.45), 0.0);
        l_res = dot(res, LUMA);
    }

    float3 chroma = res - float3(l_res, l_res, l_res);
    float max_c = max(res.r, max(res.g, res.b));
    float min_c = min(res.r, min(res.g, res.b));
    float sat_cur = (max_c > 1e-4) ? (max_c - min_c) / max_c : 0.0;
    float vib_weight = 1.0 - sat_cur * 0.45;
    float skin_guard = (g_pad1 >= 0.0) ? saturate(1.0 - g_pad1 * 0.08) : 1.0;

    if (g_style == 0u) {
        // Padrao: contraste nitido de dia, realces vivos e cor equilibrada
        float gamma_c = clamp(1.07 + (contrast_k - 1.0) * 0.09, 0.85, 1.48);
        float gain_c = 1.05 + (contrast_k - 1.0) * 0.05;
        float3 curved = pow(max(res, 1e-5), gamma_c) * gain_c;
        float lc = dot(curved, LUMA);
        float sat_boost = 1.0 + (0.24 * vibrance_k * vib_weight * skin_guard);
        res = max(lerp(float3(lc, lc, lc), curved, sat_boost), 0.0);
    } else if (g_style == 2u) {
        // Cinematografico: contraste profundo, sombras encorpadas e atmosfera rica
        float gamma_c = clamp(1.13 + (contrast_k - 1.0) * 0.10, 0.88, 1.55);
        float gain_c = 1.08 + (contrast_k - 1.0) * 0.06;
        float3 curved = pow(max(res, 1e-5), gamma_c) * gain_c;
        float lc = dot(curved, LUMA);
        float sat_boost = 1.0 + (0.34 * vibrance_k * vib_weight * skin_guard);
        res = max(lerp(float3(lc, lc, lc), curved, sat_boost), 0.0);
    } else {
        // Natural: fotorealismo limpo com separacao de profundidade e cores naturais vivas
        float gamma_c = clamp(1.04 + (contrast_k - 1.0) * 0.08, 0.85, 1.42);
        float gain_c = 1.035 + (contrast_k - 1.0) * 0.04;
        float3 curved = pow(max(res, 1e-5), gamma_c) * gain_c;
        float lc = dot(curved, LUMA);
        float sat_boost = 1.0 + (0.19 * vibrance_k * vib_weight * skin_guard);
        res = max(lerp(float3(lc, lc, lc), curved, sat_boost), 0.0);
    }

    // 4. Forca global (20% .. 500%) com ombro suave para nao estourar brancos em 500%
    float strength_k = clamp(g_mix, 0.0, 5.0);
    float3 delta = res - orig;
    res = max(orig + delta * strength_k, 0.0);
    if (g_hdr == 0) {
        res = res / (1.0 + max(res - 1.0, 0.0) * 0.58);
    }
    res += min(raw_lin, 0.0);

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

#include "bindings.hlsl"

// The land raised behind a standing cliff (the Remastered views), shown as the
// ground the Game has drawn where the land's pixel is: the terrain runs up to
// the cliff's crest as it does on the 2003 pictures, and the land cannot
// differ from the ground about it (review 2026-12-05: "Is it possible to just
// take the texture of the patches so we do not see a difference.").
//
// Stage 0 is the cliff's picture, stage 1 its twin (bk-views kit's pack
// `<state>t`: the same pixels on the same atlas), stage 2 the frame's ground
// (Renderer.copyGround), kept twice in a frame: after the terrain's tiles and
// roads and before its rivers, for the ground pass; and once more when the
// shadows, tracks and marks lie on it, for the objects' pass. The twin's red,
// in five bits: under 16 the pixel is the cliff's own; 16 and up it is land;
// 24 and up land with the cliff's wall behind it, which hides what stands
// beyond the wall. (The ground is taken where the pixel is, not straight
// below the land point by the land's height: taken there, a slope that faces
// the camera drew the ground out into streaks and a shadow on the land was
// lost.)
//
// Three passes of a frame draw such a picture. The ground pass (effect 307,
// ps_land_ground), before anything is laid on the ground: the land alone, as
// the kept ground, over the rivers. Shadows, marks and units come after it and
// lie on the land as they lie on the ground. The objects' pass draws the
// cliff's own pixels (effect 306, ps_land) at its picture's depth, then the
// land before the wall (effect 309, ps_land_hide) at the ground's depth, as
// the ground kept the second time, the shadows on it (from the first copy that
// land showed no shadow, though the land beside it did). The second pass's
// vertices carry the ground's depth, so the house behind the wall keeps its
// pixels (Tutorial 6's Ravine 42 over House 10); the rest of the land is left
// out, so it never hides a unit.
Texture2D g_texture2 : register(t2, space2);
SamplerState g_sampler2 : register(s2, space2);

struct VertexOutput {
    float4 position : SV_Position;
    float4 color : COLOR0;
    float2 uv : TEXCOORD0;
};

float land_code(VertexOutput input) {
    return floor(g_texture1.Sample(g_sampler1, input.uv).r * 31.0f + 0.5f);
}

float4 kept_ground(VertexOutput input) {
    return float4(g_texture2.Load(int3(int2(input.position.xy), 0)).rgb, 1.0f);
}

float4 ps_land(VertexOutput input) : SV_Target0 {
    float4 result = g_texture0.Sample(g_sampler0, input.uv) * input.color;
    clip(g_stage.y > 0.0f ? result.a - g_stage.y : 1.0f);
    clip(15.5f - land_code(input));
    return result;
}

float4 ps_land_hide(VertexOutput input) : SV_Target0 {
    float4 result = g_texture0.Sample(g_sampler0, input.uv) * input.color;
    clip(g_stage.y > 0.0f ? result.a - g_stage.y : 1.0f);
    clip(land_code(input) - 23.5f);
    return kept_ground(input);
}

float4 ps_land_ground(VertexOutput input) : SV_Target0 {
    float4 result = g_texture0.Sample(g_sampler0, input.uv) * input.color;
    clip(g_stage.y > 0.0f ? result.a - g_stage.y : 1.0f);
    clip(land_code(input) - 16.0f);
    return kept_ground(input);
}

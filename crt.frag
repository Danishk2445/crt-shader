#version 330 core

in  vec2 vUV;
out vec4 fragColor;

uniform sampler2D uTex;
uniform vec2  uResolution;
uniform vec2  uImageSize;
uniform float uTime;

// --- effect strengths (tweak freely; re-run, no rebuild needed) ---
const vec2  CURVATURE         = vec2(0.10, 0.13);   // x, y barrel amount
const float CHROMA_PX         = 1.5;                // chromatic aberration, ~px
const float SCANLINE_MIN      = 0.75;               // dark line darkness
const float MASK_DIM          = 0.55;               // off-channel level in RGB stripes
const float FLICKER_AMOUNT    = 0.02;               // +/- brightness
const float FLICKER_HZ        = 30.0;
const float VIGNETTE_INNER    = 0.55;
const float VIGNETTE_OUTER    = 1.15;
const float OUTPUT_GAMMA      = 0.95;               // <1 brightens after darkening

// barrel-distort UV in [0,1] around its center
vec2 barrel(vec2 uv) {
    vec2 c = uv - 0.5;
    float r2 = dot(c, c);
    c += c * r2 * CURVATURE;
    return c + 0.5;
}

void main() {
    // 1) Letterbox: fit the image inside the framebuffer preserving aspect.
    float screenA = uResolution.x / uResolution.y;
    float imageA  = uImageSize.x  / uImageSize.y;
    vec2  scale   = (screenA > imageA)
                  ? vec2(imageA / screenA, 1.0)
                  : vec2(1.0, screenA / imageA);
    vec2  fitUV   = (vUV - 0.5) / scale + 0.5;

    // outside the letterbox -> black bars (no CRT effect there)
    if (any(lessThan(fitUV, vec2(0.0))) || any(greaterThan(fitUV, vec2(1.0)))) {
        fragColor = vec4(0.0, 0.0, 0.0, 1.0);
        return;
    }

    // 2) Barrel distortion on the fitted UV; outside -> bezel (black).
    vec2 cUV = barrel(fitUV);
    if (any(lessThan(cUV, vec2(0.0))) || any(greaterThan(cUV, vec2(1.0)))) {
        fragColor = vec4(0.0, 0.0, 0.0, 1.0);
        return;
    }

    // 3) Chromatic aberration: radial offset, scaled to ~CHROMA_PX pixels.
    vec2  fromCenter = cUV - 0.5;
    vec2  caStep     = (CHROMA_PX / uResolution) * normalize(fromCenter + 1e-6) * length(fromCenter) * 2.0;
    float r = texture(uTex, cUV - caStep).r;
    float g = texture(uTex, cUV          ).g;
    float b = texture(uTex, cUV + caStep).b;
    vec3 col = vec3(r, g, b);

    // 4) RGB aperture mask: dim two of three channels per column.
    float colMod = mod(gl_FragCoord.x, 3.0);
    vec3 mask = (colMod < 1.0) ? vec3(1.0, MASK_DIM, MASK_DIM)
              : (colMod < 2.0) ? vec3(MASK_DIM, 1.0, MASK_DIM)
                               : vec3(MASK_DIM, MASK_DIM, 1.0);
    // slot-mask feel: shift the triad on every other row
    if (mod(floor(gl_FragCoord.y), 2.0) >= 1.0) {
        mask = mask.gbr;
    }
    col *= mask;

    // 5) Scanlines: one dark line per pixel row.
    float scan = mix(SCANLINE_MIN, 1.0, 0.5 + 0.5 * cos(gl_FragCoord.y * 3.14159265));
    col *= scan;

    // 6) Flicker: subtle global brightness wobble.
    col *= 1.0 + FLICKER_AMOUNT * sin(uTime * 6.2831853 * FLICKER_HZ);

    // 7) Vignette.
    float v = 1.0 - smoothstep(VIGNETTE_INNER, VIGNETTE_OUTER, length(fitUV - 0.5) * 1.4142);
    col *= v;

    // 8) Compensate darkening.
    col = pow(max(col, 0.0), vec3(OUTPUT_GAMMA));

    fragColor = vec4(col, 1.0);
}

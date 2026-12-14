#pragma once
// Shared GLSL for the JUCE editor (OpenGL 2.1 / GLSL 120 compatible — JUCE's
// default context). A reduced, stateless sibling of the HTML visualiser's
// source shader: plasma / tunnel / mandala / cellular, kaleidoscope fold,
// palette cycling and audio-reactive pumps. The HTML version additionally has
// the feedback (ping-pong) pass, image/webcam sources and gyroid raymarch;
// those need render-target plumbing a plain JUCE editor deliberately avoids.

namespace psyche
{
inline const char* vertexShader = R"GLSL(
    attribute vec2 position;
    varying vec2 vUv;
    void main()
    {
        vUv = position * 0.5 + 0.5;
        gl_Position = vec4 (position, 0.0, 1.0);
    }
)GLSL";

inline const char* fragmentShader = R"GLSL(
    uniform vec2  uRes;
    uniform float uTime, uWarp, uTunnel, uSpiral, uHueSpeed, uGlow, uReact;
    uniform float uHue, uBass, uMid, uHigh, uFlux;
    uniform float uZoom, uShear, uSwirl, uBend, uDrift, uFlow;
    uniform float uSubPulse, uFluxLow, uFluxMid, uFluxHigh;
    uniform float uRot, uSpin, uTiles, uPolar, uBreathe, uMorph, uRipple, uLens, uShake, uGlitch;
    uniform float uSat, uContrast, uPosterize, uInvert, uSolarize, uNeon, uMosaic, uScan, uGrain, uVignette;
    uniform int   uMode, uFaces;
    varying vec2 vUv;

    float hash21 (vec2 p)
    {
        p = fract (p * vec2 (234.34, 435.345));
        p += dot (p, p + 34.23);
        return fract (p.x * p.y);
    }
    float vnoise (vec2 p)
    {
        vec2 i = floor (p), f = fract (p);
        f = f * f * (3.0 - 2.0 * f);
        return mix (mix (hash21 (i), hash21 (i + vec2 (1, 0)), f.x),
                    mix (hash21 (i + vec2 (0, 1)), hash21 (i + vec2 (1, 1)), f.x), f.y);
    }
    float fbm (vec2 p)
    {
        float v = 0.0, a = 0.5;
        mat2 m = mat2 (1.6, 1.2, -1.2, 1.6);
        for (int i = 0; i < 4; ++i) { v += a * (vnoise (p) * 2.0 - 1.0); p = m * p * 1.02; a *= 0.5; }
        return v * 0.5 + 0.5;
    }
    mat2 rot2 (float a) { float c = cos (a), s = sin (a); return mat2 (c, -s, s, c); }
    float n2 (vec2 p) { return vnoise (p) * 0.65 + vnoise (p * 2.13 + 7.3) * 0.35; }
    vec2 curlField (vec2 p)
    {
        float e = 0.18;
        float gx = n2 (p + vec2 (e, 0.0)) - n2 (p - vec2 (e, 0.0));
        float gy = n2 (p + vec2 (0.0, e)) - n2 (p - vec2 (0.0, e));
        return vec2 (-gy, gx);
    }
    vec3 palette (float t) { return 0.5 + 0.5 * cos (6.28318 * (t + vec3 (0.0, 0.33, 0.67))); }
    vec3 hueRot (vec3 c, float h)
    {
        float a = h * 6.28318, cs = cos (a), sn = sin (a);
        vec3 k = vec3 (0.57735);
        return c * cs + cross (k, c) * sn + k * dot (k, c) * (1.0 - cs);
    }
    vec3 voro (vec2 p, out float edge)
    {
        vec2 ip = floor (p), fp = fract (p);
        float f1 = 8.0, f2 = 8.0, id = 0.0;
        for (int j = -1; j <= 1; ++j)
        for (int i = -1; i <= 1; ++i)
        {
            vec2 g = vec2 (float (i), float (j));
            vec2 o = vec2 (hash21 (ip + g), hash21 (ip + g + 19.19));
            vec2 r = g + o - fp;
            float d = dot (r, r);
            if (d < f1) { f2 = f1; f1 = d; id = hash21 (ip + g + 3.1); }
            else if (d < f2) f2 = d;
        }
        edge = sqrt (f2) - sqrt (f1);
        return vec3 (sqrt (f1), id, edge);
    }

    void main()
    {
        float asp = uRes.x / max (uRes.y, 1.0);
        vec2 muv = vUv;
        if (uMosaic > 0.001) { vec2 g = vec2 (mix (320.0, 12.0, uMosaic) * asp, mix (320.0, 12.0, uMosaic)); muv = (floor (muv * g) + 0.5) / g; }
        vec2 p = (muv - 0.5) * vec2 (asp, 1.0);
        p.x += uShear * p.y;
        p *= 1.0 + uLens * dot (p, p);
        p += uShake * (0.02 + uSubPulse * uReact * 0.9 + uFlux * uReact * 0.35) * 0.035 * vec2 (sin (uTime * 47.0), cos (uTime * 39.0));
        p += uDrift * 0.28 * vec2 (sin (uTime * 0.11), cos (uTime * 0.09));
        p /= max (uZoom, 0.05);
        p /= (1.0 + uBass * uReact * 0.22 + uFlux * uReact * 0.08 + uSubPulse * uReact * 0.12)
            * (1.0 + (0.08 + 0.35 * uBreathe) * sin (uTime * 1.3 + uBass * 3.0));
        {   // glitch slices: hash(row, time-step) shoves the row sideways, flux-gated
            float gh = hash21 (vec2 (floor (p.y * 24.0), floor (uTime * 9.0)));
            p.x += uGlitch * step (0.8, gh) * (gh - 0.9) * 0.4 * (1.0 + uFlux * uReact * 4.0 + uFluxHigh * uReact * 3.0);
        }

        float r0 = max (length (p), 1e-4);
        float r  = pow (r0, 1.0 / (1.0 + uTunnel * 0.35));
        float a  = atan (p.y, p.x)
                 + uSpiral * r * (1.0 + uMid * uReact * 0.7 + uFluxMid * uReact * 0.4)
                 + uBend * 0.6 * sin (r * 5.0 + uTime * 0.3)
                 + uTime * (0.08 + uRot)
                 + uSwirl * 0.5 / (r + 0.25);
        float ap = abs (mod (a, 6.28318) - 3.14159) / 3.14159;
        if (uFaces > 1)
        {
            float s = 6.28318 / float (uFaces);
            a = abs (mod (a, s) - s * 0.5);
        }
        vec2 kp = rot2 (uTime * uSpin) * (r * vec2 (cos (a), sin (a))) * uTiles;
        kp = mix (kp, vec2 (ap, r * 1.2) * uTiles, uPolar); // polar-warp blend (ridged/marble feel on plasma)

        vec3 col;
        if (uMode == 1)          // tunnel
        {
            float depth = 0.38 / max (r0, 0.015) + uTime * (0.55 + uBass * uReact * 0.7);
            float ang = atan (p.y, p.x);
            float n = fbm (vec2 (depth * 0.55, ang * 1.8) + vec2 (0.0, -uTime * 0.25));
            float rings = 0.5 + 0.5 * sin (depth * 13.0 - uTime * 2.0 + n * 7.0);
            float ribs  = 0.5 + 0.5 * sin (ang * float (max (uFaces, 2)) + uSpiral * depth * 0.4);
            col = palette (depth * 0.055 + n * 0.55 + uTime * 0.01);
            col *= 0.28 + rings * 0.85 * (0.45 + 0.55 * ribs);
            col += smoothstep (0.85, 1.0, rings) * uNeon * 0.5 * palette (n);
            col *= 0.55 + 0.45 * smoothstep (0.0, 0.5, r0); // centre fade
        }
        else if (uMode == 2)     // mandala
        {
            float mr = r * 3.2;
            vec2 mp = vec2 (a * 2.4 + uSpiral * 2.0 / (r + 0.25), mr - uTime * 0.5);
            float n = fbm (mp * 1.3 + vec2 (uTime * 0.08, 0.0));
            float rings = 0.5 + 0.5 * sin (mr * 9.0 - a * float (max (uFaces, 2)) + uTime * 1.5 + n * 8.0);
            col = palette (r * 0.75 + n * 0.6 - uTime * 0.02);
            col *= 0.30 + rings * 0.75;
        }
        else if (uMode == 3)     // cellular
        {
            float edge;
            vec3 v = voro (kp * 5.4 + vec2 (sin (uTime * 0.25), cos (uTime * 0.19)) * (0.15 + 0.45 * uMorph), edge);
            col = palette (v.y * 0.9 + v.x * 0.35 - uTime * 0.01);
            col *= 0.45 + 0.55 * (1.0 - v.x * 0.5);
            col = mix (col, col * 1.9, smoothstep (0.16, 0.0, edge) * (0.25 + 0.75 * uNeon));
            col += smoothstep (0.06, 0.0, v.x) * uNeon * 0.4;
        }
        else if (uMode == 4)     // flowfield — tracer rides a curl field
        {
            vec2 fp = kp * 1.9 + vec2 (uTime * 0.03, -uTime * 0.021);
            vec2 pos = fp;
            float dens = 0.0;
            for (int i = 0; i < 28; ++i)
            {
                vec2 vel = curlField (pos * 1.35 + vec2 (uTime * 0.05, -uTime * 0.04)) * (1.6 + uFlow);
                pos += vel * 0.14;
                dens += n2 (pos * 2.1 - uTime * 0.04) * exp (-float (i) * 0.07);
            }
            float dn = dens / 9.0;
            col = palette (dn * 0.85 - uTime * 0.01);
            col *= 0.22 + 0.95 * clamp (dn, 0.0, 1.2);
            col += smoothstep (0.75, 1.05, dn) * 0.6 * palette (dn + 0.4);
        }
        else if (uMode == 5)     // truchet — flipping arc tiles
        {
            vec2 gp = kp * 3.4 + vec2 (uTime * 0.03, -uTime * 0.022);
            gp += curlField (gp * 0.7) * uFlow * 0.18;
            vec2 ip = floor (gp), fp2 = fract (gp);
            float h = hash21 (ip);
            float flipPhase = fract (h * 3.7 + uTime * (0.06 + uBass * uReact * 0.25));
            float rotQ = (h > 0.5 ? 1.0 : 0.0) + step (0.82, flipPhase);
            vec2 tp = rot2 (rotQ * 1.5708) * (fp2 - 0.5) + 0.5;
            float d1 = abs (length (tp) - 0.5);
            float d2 = abs (length (tp - vec2 (1.0)) - 0.5);
            float arc = smoothstep (0.16, 0.05, min (d1, d2));
            vec3 tileCol = palette (h * 0.9 + length (kp) * 0.25 - uTime * 0.008);
            col = mix (palette (h * 0.9 + 0.5 - uTime * 0.008) * 0.30, tileCol * (0.55 + 0.8 * arc), arc);
            col *= 0.75 + 0.45 * arc;
        }
        else                     // plasma — domain-warped FBM (default)
        {
            vec2 pp = kp * 2.3 + vec2 (uTime * 0.045, -uTime * 0.03);
            pp += uMorph * 0.25 * vec2 (sin (pp.y * 1.7 + uTime * 0.6), cos (pp.x * 1.5 - uTime * 0.5));
            pp.y += uRipple * 0.15 * sin (pp.x * 3.0 + uTime * 2.0);
            vec2 q  = vec2 (fbm (pp), fbm (pp + vec2 (5.2, 1.3)));
            vec2 rr = vec2 (fbm (pp + uWarp * 3.2 * q + vec2 (1.7, 9.2) + uTime * 0.16),
                            fbm (pp + uWarp * 3.2 * q + vec2 (8.3, 2.8) - uTime * 0.12));
            float f = fbm (pp + uWarp * 4.0 * rr);
            col = palette (f * 1.1 + length (q) * 0.7 + length (rr) * 0.3 + uTime * 0.015);
            col *= 0.45 + 0.9 * f;
        }

        // grade stack (sat/contrast/posterize/invert/solarize) — display-only, like the HTML post pass
        float lum2 = dot (col, vec3 (0.299, 0.587, 0.114));
        col = mix (vec3 (lum2), col, uSat);
        col = (col - 0.5) * uContrast + 0.5;
        if (uPosterize > 0.001) { float pn = mix (24.0, 3.0, uPosterize); col = floor (col * pn + 0.5) / pn; }
        col = mix (col, 1.0 - col, uInvert);
        if (uSolarize > 0.001) col = mix (col, mix (col, 1.0 - col, step (0.5, col)), uSolarize);

        col = hueRot (col, uHue + uTime * uHueSpeed * 0.02);
        col *= 1.0 + uFlux * uReact * 0.18 * uGlow + uFluxHigh * uReact * 0.10 + uBass * uReact * 0.06;
        col *= 1.0 - uVignette * smoothstep (0.45, 1.15, length ((vUv - 0.5) * vec2 (asp, 1.0)));
        col *= 1.0 - uScan * 0.4 * (0.5 + 0.5 * sin (vUv.y * uRes.y * 1.5708));
        col += (hash21 (vUv * uRes * 0.5 + fract (uTime)) - 0.5) * min (uGrain, 0.5) * 0.38 * (0.5 + uFluxHigh * uReact * 1.5);
        gl_FragColor = vec4 (clamp (col, 0.0, 1.0), 1.0);
    }
)GLSL";
} // namespace psyche

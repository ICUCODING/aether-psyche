/*{
    "DESCRIPTION": "Aether Psyche — kaleidoscope plasma/tunnel/mandala/cellular visualiser (stateless ISF grade of Aether V5). Connect an audioFFT input image if your host provides one (Videosync / PX-Stream do); otherwise drive the parameters by hand or with Live automation.",
    "CREDIT": "Aether V5 (Three.js) — ISF port. Techniques: iq domain-warped FBM, polar kaleidoscope, voronoi cellular. See ../RESEARCH.md",
    "INPUTS": [
        { "NAME": "mode", "LABEL": "Generator (0 Plasma, 1 Tunnel, 2 Mandala, 3 Cellular, 4 Flowfield, 5 Truchet)", "TYPE": "float", "DEFAULT": 0.0, "MIN": 0.0, "MAX": 5.0 },
        { "NAME": "faces", "LABEL": "Faces", "TYPE": "float", "DEFAULT": 8.0, "MIN": 1.0, "MAX": 32.0 },
        { "NAME": "warp", "LABEL": "Domain warp", "TYPE": "float", "DEFAULT": 0.8, "MIN": 0.0, "MAX": 2.0 },
        { "NAME": "tunnel", "LABEL": "Tunnel", "TYPE": "float", "DEFAULT": 0.6, "MIN": 0.0, "MAX": 2.0 },
        { "NAME": "spiral", "LABEL": "Spiral", "TYPE": "float", "DEFAULT": 1.2, "MIN": 0.0, "MAX": 3.0 },
        { "NAME": "swirl", "LABEL": "Swirl", "TYPE": "float", "DEFAULT": 0.4, "MIN": 0.0, "MAX": 3.0 },
        { "NAME": "zoom", "LABEL": "Base zoom", "TYPE": "float", "DEFAULT": 1.0, "MIN": 0.25, "MAX": 3.0 },
        { "NAME": "shear", "LABEL": "Shear / skew", "TYPE": "float", "DEFAULT": 0.0, "MIN": -1.0, "MAX": 1.0 },
        { "NAME": "flow", "LABEL": "Flow-field melt", "TYPE": "float", "DEFAULT": 0.0, "MIN": 0.0, "MAX": 2.0 },
        { "NAME": "vidMix", "LABEL": "Video/image input mix (host inputImage)", "TYPE": "float", "DEFAULT": 0.0, "MIN": 0.0, "MAX": 1.0 },
        { "NAME": "audioReact", "LABEL": "Audio reactivity (needs audioFFT input)", "TYPE": "float", "DEFAULT": 1.0, "MIN": 0.0, "MAX": 2.0 },
        { "NAME": "audioFFT", "LABEL": "Audio FFT (optional, host-supplied)", "TYPE": "audioFFT" }
    ]
}*/

float hash21(vec2 p){ p=fract(p*vec2(234.34,435.345)); p+=dot(p,p+34.23); return fract(p.x*p.y); }
float vnoise(vec2 p){ vec2 i=floor(p),f=fract(p); f=f*f*(3.0-2.0*f);
    return mix(mix(hash21(i),hash21(i+vec2(1,0)),f.x), mix(hash21(i+vec2(0,1)),hash21(i+vec2(1,1)),f.x), f.y); }
float fbm(vec2 p){ float v=0.0,a=0.5; mat2 m=mat2(1.6,1.2,-1.2,1.6);
    for(int i=0;i<4;i++){ v+=a*(vnoise(p)*2.0-1.0); p=m*p*1.02; a*=0.5; } return v*0.5+0.5; }
vec3 palette(float t){ return 0.5+0.5*cos(6.28318*(t+vec3(0.0,0.33,0.67))); }
mat2 rot2(float a){ float c=cos(a),s=sin(a); return mat2(c,-s,s,c); }
float n2(vec2 p){ return vnoise(p)*0.65+vnoise(p*2.13+7.3)*0.35; }
vec2 curlField(vec2 p){ float e=0.18;
    float gx=n2(p+vec2(e,0.))-n2(p-vec2(e,0.));
    float gy=n2(p+vec2(0.,e))-n2(p-vec2(0.,e));
    return vec2(-gy,gx); }
vec3 voro(vec2 p, out float edge){
    vec2 ip=floor(p),fp=fract(p); float f1=8.0,f2=8.0,id=0.0;
    for(int j=-1;j<=1;j++) for(int i=-1;i<=1;i++){
        vec2 g=vec2(float(i),float(j));
        vec2 o=vec2(hash21(ip+g),hash21(ip+g+19.19));
        vec2 r=g+o-fp; float d=dot(r,r);
        if(d<f1){f2=f1;f1=d;id=hash21(ip+g+3.1);} else if(d<f2) f2=d; }
    edge=sqrt(f2)-sqrt(f1); return vec3(sqrt(f1),id,edge); }

void main()
{
    // Optional host-supplied FFT image (declared in INPUTS above): sample a few
    // bands out of it. Hosts that don't connect it deliver black -> the bands
    // stay 0 and the shader still animates from TIME + parameters. Safe.
    float bass = IMG_PIXEL(audioFFT, vec2(0.06, 0.5)).r;
    float mid  = IMG_PIXEL(audioFFT, vec2(0.35, 0.5)).r;
    float high = IMG_PIXEL(audioFFT, vec2(0.80, 0.5)).r;

    vec2 uv = isf_FragNormCoord;
    float asp = RENDERSIZE.x / max(RENDERSIZE.y, 1.0);
    vec2 p = (uv - 0.5) * vec2(asp, 1.0);
    p.x += shear * p.y;
    p /= max(zoom, 0.05);
    p /= (1.0 + bass * audioReact * 0.22) * (1.0 + 0.25 * sin(TIME * 1.3 + bass * 3.0));

    float r0 = max(length(p), 1e-4);
    float r  = pow(r0, 1.0 / (1.0 + tunnel * 0.35));
    float a  = atan(p.y, p.x) + spiral * r * (1.0 + mid * audioReact * 0.7)
             + TIME * 0.08 + swirl * 0.5 / (r + 0.25);
    if (faces > 1.5) { float s = 6.28318 / floor(faces + 0.5); a = abs(mod(a, s) - s * 0.5); }
    vec2 kp = r * vec2(cos(a), sin(a));

    vec3 col;
    int m = int(mode + 0.5);
    if (m == 1) {
        float depth = 0.38 / max(r0, 0.015) + TIME * (0.55 + bass * audioReact * 0.7);
        float ang = atan(p.y, p.x);
        float n = fbm(vec2(depth * 0.55, ang * 1.8) + vec2(0.0, -TIME * 0.25));
        float rings = 0.5 + 0.5 * sin(depth * 13.0 - TIME * 2.0 + n * 7.0);
        float ribs = 0.5 + 0.5 * sin(ang * max(faces, 2.0) + spiral * depth * 0.4);
        col = palette(depth * 0.055 + n * 0.55 + TIME * 0.01);
        col *= 0.28 + rings * 0.85 * (0.45 + 0.55 * ribs);
    } else if (m == 2) {
        float mr = r * 3.2;
        vec2 mp = vec2(a * 2.4 + spiral * 2.0 / (r + 0.25), mr - TIME * 0.5);
        float n = fbm(mp * 1.3 + vec2(TIME * 0.08, 0.0));
        float rings = 0.5 + 0.5 * sin(mr * 9.0 - a * max(faces, 2.0) + TIME * 1.5 + n * 8.0);
        col = palette(r * 0.75 + n * 0.6 - TIME * 0.02);
        col *= 0.30 + rings * 0.75;
    } else if (m == 3) {
        float edge; vec3 v = voro(kp * 5.4 + vec2(sin(TIME * 0.25), cos(TIME * 0.19)) * 0.4, edge);
        col = palette(v.y * 0.9 + v.x * 0.35 - TIME * 0.01);
        col *= 0.45 + 0.55 * (1.0 - v.x * 0.5);
        col = mix(col, col * 1.9, smoothstep(0.16, 0.0, edge));
    } else if (m == 4) { /* flowfield */
        vec2 fp = kp * 1.9 + vec2(TIME * 0.03, -TIME * 0.021);
        vec2 pos = fp; float dens = 0.0;
        for (int i = 0; i < 28; ++i) {
            vec2 vel = curlField(pos * 1.35 + vec2(TIME * 0.05, -TIME * 0.04)) * (1.6 + flow + mid * audioReact * 0.8);
            pos += vel * 0.14;
            dens += n2(pos * 2.1 - TIME * 0.04) * exp(-float(i) * 0.07);
        }
        float dn = dens / 9.0;
        col = palette(dn * 0.85 - TIME * 0.01) * (0.22 + 0.95 * clamp(dn, 0.0, 1.2));
    } else if (m == 5) { /* truchet */
        vec2 gp = kp * 3.4 + vec2(TIME * 0.03, -TIME * 0.022);
        gp += curlField(gp * 0.7) * flow * 0.18;
        vec2 ip = floor(gp), fp = fract(gp);
        float h = hash21(ip);
        float flipPhase = fract(h * 3.7 + TIME * (0.06 + bass * audioReact * 0.25));
        float rotQ = (h > 0.5 ? 1.0 : 0.0) + step(0.82, flipPhase);
        vec2 tp = rot2(rotQ * 1.5708) * (fp - 0.5) + 0.5;
        float arc = smoothstep(0.16, 0.05, min(abs(length(tp) - 0.5), abs(length(tp - vec2(1.0)) - 0.5)));
        vec3 tileCol = palette(h * 0.9 + length(kp) * 0.25 - TIME * 0.008);
        col = mix(palette(h * 0.9 + 0.5 - TIME * 0.008) * 0.30, tileCol * (0.55 + 0.8 * arc), arc) * (0.75 + 0.45 * arc);
    } else {
        vec2 pp = kp * 2.3 + vec2(TIME * 0.045, -TIME * 0.03);
        vec2 q  = vec2(fbm(pp), fbm(pp + vec2(5.2, 1.3)));
        vec2 rr = vec2(fbm(pp + warp * 3.2 * q + vec2(1.7, 9.2) + TIME * 0.16),
                       fbm(pp + warp * 3.2 * q + vec2(8.3, 2.8) - TIME * 0.12));
        float f = fbm(pp + warp * 4.0 * rr);
        col = palette(f * 1.1 + length(q) * 0.7 + length(rr) * 0.3 + TIME * 0.015);
        col *= 0.45 + 0.9 * f;
    }

    /* Optional host video/image input (ISF inputImage — PX-Stream/Videosync can
       feed a camera or clip here). Black when the host provides none, so this
       is a no-op at vidMix=0 and safe either way. Flow-melted + pigment-multiplied
       so footage becomes living colour rather than a pasted rectangle. */
    if (vidMix > 0.001) {
        vec2 vuv = uv + curlField(uv * 3.1 + vec2(TIME * 0.05, -TIME * 0.037)) * flow * 0.045;
        vec3 vcol = IMG_PIXEL(inputImage, clamp(vuv, 0.0, 1.0)).rgb;
        col = mix(col, vcol * col * 2.2 + vcol * 0.25, vidMix);
    }
    col = mix(col, col * palette(r * 0.7 + TIME * 0.02) * 2.0, 0.15);
    col *= 1.0 - 0.3 * smoothstep(0.45, 1.15, length((uv - 0.5) * vec2(asp, 1.0)));
    gl_FragColor = vec4(clamp(col, 0.0, 1.0), 1.0);
}

// WebGL2 host: loads the state written by src/state.cpp, draws a frame with gpu/scene.frag,
// then resolves supersampling, blooms, grades and sets the captions.
const VS = `#version 300 es
in vec2 pos; void main() { gl_Position = vec4(pos, 0.0, 1.0); }`;

const POST_HEAD = `#version 300 es
precision highp float; out vec4 o;`;
const RESOLVE = POST_HEAD + `
uniform sampler2D src; uniform int ss;
void main() { ivec2 b = ivec2(gl_FragCoord.xy) * ss; vec3 c = vec3(0.0);
  for (int j = 0; j < 4; j++) for (int i = 0; i < 4; i++) if (i < ss && j < ss) c += texelFetch(src, b + ivec2(i, j), 0).rgb;
  o = vec4(c / float(ss * ss), 1.0); }`;
const BRIGHT = POST_HEAD + `
uniform sampler2D src; uniform vec2 px; uniform float exposure;
void main() { vec2 uv = gl_FragCoord.xy * px; vec3 c = vec3(0.0);
  for (int j = -1; j <= 2; j += 2) for (int i = -1; i <= 2; i += 2) c += texture(src, uv + vec2(i, j) * px * 0.25).rgb;
  c *= 0.25 * exposure; float l = dot(c, vec3(0.333)); o = vec4(c * clamp((l - 0.5) * 1.5, 0.0, 1.0), 1.0); }`;
const BLUR = POST_HEAD + `
uniform sampler2D src; uniform vec2 px; uniform vec2 dir;
void main() { vec2 uv = gl_FragCoord.xy * px; vec3 c = vec3(0.0); float w = 0.0;
  for (int i = -8; i <= 8; i++) { float k = exp(-float(i * i) / 18.0); c += texture(src, uv + dir * px * float(i)).rgb * k; w += k; }
  o = vec4(c / w, 1.0); }`;
const FINAL = POST_HEAD + `
uniform sampler2D img, bloomA, bloomB; uniform vec2 res; uniform vec4 grade; uniform float frame, letterbox;
uint hash32(uint n) { n ^= n >> 16; n *= 0x7feb352du; n ^= n >> 15; n *= 0x846ca68bu; return n ^ (n >> 16); }
float tone(float x) { x = max(x, 0.0); return clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0); }
void main() {
  vec2 uv = gl_FragCoord.xy / res;
  float exposure = grade.x, fade = grade.y, dread = grade.z, flash = grade.w;
  // a faint chromatic fringe toward the edges
  vec2 dc = (uv - 0.5) * 0.0025 * dread;
  vec3 c = vec3(texture(img, uv + dc).r, texture(img, uv).g, texture(img, uv - dc).b) * exposure;
  c += texture(bloomA, uv).rgb * 0.35 + texture(bloomB, uv).rgb * 0.5;
  float lum = dot(c, vec3(0.2126, 0.7152, 0.0722));
  c = mix(c, vec3(lum), 0.15 + 0.4 * dread);                                 // drained of colour
  c *= mix(vec3(0.86, 1.0, 1.04), vec3(1.04, 1.0, 0.9), clamp(lum * 2.0, 0.0, 1.0)); // teal shadows, sallow highlights
  c = max(c - 0.003 * dread, 0.0);                                           // crushed blacks
  vec2 d = vec2(uv.x - 0.5, (uv.y - 0.5) * 0.75);
  c *= 1.0 - (0.55 + 0.5 * dread) * dot(d, d) * 1.6;
  vec3 t = vec3(tone(c.r), tone(c.g), tone(c.b));
  t = pow(t, vec3(1.0 / 2.2));
  uint s = hash32(uint(gl_FragCoord.x) * 1973u + uint(gl_FragCoord.y) * 9277u + uint(frame) * 26699u);
  float g = (float(s >> 8) / 16777216.0 - 0.5) * (0.035 + 0.045 * dread) * (1.0 - t.g * 0.5);
  t += vec3(g);
  t = mix(t, vec3(1.0, 0.97, 0.92), flash * 0.85);
  t *= fade;
  float bar = (1.0 - letterbox) * 0.5;
  if (uv.y < bar || uv.y > 1.0 - bar) t = vec3(0.0);
  o = vec4(clamp(t, 0.0, 1.0), 1.0);
}`;

export class Film {
  async load(base = '../out/gpu/') {
    const get = (f) => fetch(base + f);
    const [layout, frag, meta, frames, scene] = await Promise.all([
      get('layout.glsl').then(r => r.text()), fetch('scene.frag').then(r => r.text()), get('meta.json').then(r => r.json()),
      get('frames.f32').then(r => r.arrayBuffer()), get('scene.f32').then(r => r.arrayBuffer())]);
    this.meta = meta; this.frames = new Float32Array(frames); this.sceneData = new Float32Array(scene);
    this.sceneSrc = '#version 300 es\nprecision highp float;\nprecision highp int;\nprecision highp sampler2D;\n' + layout + '\n' + frag;
    this.caps = new Map(meta.captions.map(([f, lines]) => [f, lines]));
  }
  setup(width, height, ss = 1, canvas = null) {
    this.W = width; this.H = height; this.ss = ss;
    const gc = document.createElement('canvas'); gc.width = width; gc.height = height;
    const gl = this.gl = gc.getContext('webgl2', { antialias: false, preserveDrawingBuffer: true });
    if (!gl) throw new Error('WebGL2 is not available');
    if (!gl.getExtension('EXT_color_buffer_float')) throw new Error('EXT_color_buffer_float is not available');
    gl.getExtension('OES_texture_float_linear');
    this.glCanvas = gc;
    this.out = canvas || document.createElement('canvas'); this.out.width = width; this.out.height = height;
    this.ctx = this.out.getContext('2d');
    const vb = gl.createBuffer(); gl.bindBuffer(gl.ARRAY_BUFFER, vb);
    gl.bufferData(gl.ARRAY_BUFFER, new Float32Array([-1, -1, 3, -1, -1, 3]), gl.STATIC_DRAW);
    const prog = (fs, name) => {
      const p = gl.createProgram();
      for (const [type, src] of [[gl.VERTEX_SHADER, VS], [gl.FRAGMENT_SHADER, fs]]) {
        const s = gl.createShader(type); gl.shaderSource(s, src); gl.compileShader(s);
        if (!gl.getShaderParameter(s, gl.COMPILE_STATUS)) throw new Error(name + ': ' + gl.getShaderInfoLog(s));
        gl.attachShader(p, s);
      }
      gl.bindAttribLocation(p, 0, 'pos'); gl.linkProgram(p);
      if (!gl.getProgramParameter(p, gl.LINK_STATUS)) throw new Error(name + ' link: ' + gl.getProgramInfoLog(p));
      const u = {}; const n = gl.getProgramParameter(p, gl.ACTIVE_UNIFORMS);
      for (let i = 0; i < n; i++) { const a = gl.getActiveUniform(p, i); const nm = a.name.replace('[0]', ''); u[nm] = gl.getUniformLocation(p, a.name); }
      return { p, u };
    };
    this.pScene = prog(this.sceneSrc, 'scene'); this.pResolve = prog(RESOLVE, 'resolve'); this.pBright = prog(BRIGHT, 'bright');
    this.pBlur = prog(BLUR, 'blur'); this.pFinal = prog(FINAL, 'final');
    gl.enableVertexAttribArray(0); gl.vertexAttribPointer(0, 2, gl.FLOAT, false, 0, 0);
    const target = (w, h, filter = gl.LINEAR) => {
      const t = gl.createTexture(); gl.bindTexture(gl.TEXTURE_2D, t);
      gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA16F, w, h, 0, gl.RGBA, gl.HALF_FLOAT, null);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, filter); gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, filter);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE); gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
      const fb = gl.createFramebuffer(); gl.bindFramebuffer(gl.FRAMEBUFFER, fb);
      gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.COLOR_ATTACHMENT0, gl.TEXTURE_2D, t, 0);
      return { t, fb, w, h };
    };
    this.hdr = target(width * ss, height * ss, gl.NEAREST);
    this.img = target(width, height);
    const bw = Math.max(1, width >> 2), bh = Math.max(1, height >> 2);
    this.b0 = target(bw, bh); this.b1 = target(bw, bh); this.bA = target(bw, bh); this.bB = target(bw, bh);
    // static scene data
    this.sceneTex = gl.createTexture(); gl.bindTexture(gl.TEXTURE_2D, this.sceneTex);
    gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA32F, this.meta.texW, this.meta.texH, 0, gl.RGBA, gl.FLOAT, this.sceneData);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.NEAREST); gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.NEAREST);
  }
  frameState(f) { const n = this.meta.nslot * 4; return this.frames.subarray(f * n, f * n + n); }
  pass(prog, tgt, setup) {
    const gl = this.gl; gl.useProgram(prog.p);
    gl.bindFramebuffer(gl.FRAMEBUFFER, tgt ? tgt.fb : null);
    gl.viewport(0, 0, tgt ? tgt.w : this.W, tgt ? tgt.h : this.H);
    setup(prog.u); gl.drawArrays(gl.TRIANGLES, 0, 3);
  }
  tex(unit, t) { const gl = this.gl; gl.activeTexture(gl.TEXTURE0 + unit); gl.bindTexture(gl.TEXTURE_2D, t); return unit; }
  // Draw one frame into the output canvas. Override the camera with cam = [px,py,pz,tx,ty,tz,fov].
  render(f, { cam = null, tileRows = 64, captions = true } = {}) {
    const gl = this.gl;
    f = Math.max(0, Math.min(this.meta.frames - 1, f | 0));
    const st = new Float32Array(this.frameState(f));
    if (cam) { st.set([cam[0], cam[1], cam[2], cam[6]], 0); st.set([cam[3], cam[4], cam[5], 0], 4); }
    // scene, in strips so no single draw runs long enough to trip a GPU watchdog
    gl.useProgram(this.pScene.p);
    gl.bindFramebuffer(gl.FRAMEBUFFER, this.hdr.fb); gl.viewport(0, 0, this.hdr.w, this.hdr.h);
    gl.uniform4fv(this.pScene.u.F, st); gl.uniform2f(this.pScene.u.RES, this.hdr.w, this.hdr.h);
    gl.uniform1i(this.pScene.u.D, this.tex(0, this.sceneTex));
    gl.enable(gl.SCISSOR_TEST);
    for (let y = 0; y < this.hdr.h; y += tileRows) { gl.scissor(0, y, this.hdr.w, tileRows); gl.drawArrays(gl.TRIANGLES, 0, 3); gl.flush(); }
    gl.disable(gl.SCISSOR_TEST);
    const G = 6 * 4; // GRADE slot: exposure, fade, dread, flash
    const grade = [st[G], st[G + 1], st[G + 2], st[G + 3]];
    this.pass(this.pResolve, this.img, u => { gl.uniform1i(u.src, this.tex(0, this.hdr.t)); gl.uniform1i(u.ss, this.ss); });
    const bpx = [1 / this.b0.w, 1 / this.b0.h];
    this.pass(this.pBright, this.b0, u => { gl.uniform1i(u.src, this.tex(0, this.img.t)); gl.uniform2fv(u.px, bpx); gl.uniform1f(u.exposure, grade[0]); });
    const blur = (src, dst, dir) => this.pass(this.pBlur, dst, u => { gl.uniform1i(u.src, this.tex(0, src.t)); gl.uniform2fv(u.px, bpx); gl.uniform2fv(u.dir, dir); });
    blur(this.b0, this.b1, [1, 0]); blur(this.b1, this.bA, [0, 1]);
    blur(this.bA, this.b1, [3, 0]); blur(this.b1, this.bB, [0, 3]);
    this.pass(this.pFinal, null, u => {
      gl.uniform1i(u.img, this.tex(0, this.img.t)); gl.uniform1i(u.bloomA, this.tex(1, this.bA.t)); gl.uniform1i(u.bloomB, this.tex(2, this.bB.t));
      gl.uniform2f(u.res, this.W, this.H); gl.uniform4fv(u.grade, grade); gl.uniform1f(u.frame, f); gl.uniform1f(u.letterbox, (16 / 9) / 2.39);
    });
    gl.finish();
    const c = this.ctx;
    c.drawImage(this.glCanvas, 0, 0);
    const lines = captions && !cam ? this.caps.get(f) : null;
    if (lines) for (const [text, italic, size, y, alpha, track] of lines) {
      const px = size * this.H / 720;
      c.font = `${italic ? 'italic ' : ''}${px.toFixed(1)}px "Cormorant Garamond", "EB Garamond", Garamond, "Liberation Serif", "FreeSerif", serif`;
      c.letterSpacing = `${(track * px).toFixed(2)}px`;
      c.textAlign = 'center'; c.textBaseline = 'alphabetic';
      c.shadowColor = `rgba(0,0,0,${0.8 * alpha})`; c.shadowBlur = px * 0.35;
      c.fillStyle = `rgba(226,221,208,${alpha})`;
      c.fillText(text, this.W / 2, y * this.H);
      c.shadowBlur = 0;
    }
    return this.out;
  }
}

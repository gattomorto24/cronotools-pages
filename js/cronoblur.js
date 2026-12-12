/* =========================================================
   CronoBlur™ Engine — vetro liquido WebGL2 per CronoTools
   ---------------------------------------------------------
   Come funziona
   1. Sfondo "aurora" procedurale (shader) con i colori del tema
      attivo, disegnato su un canvas fisso DIETRO la pagina.
   2. Il blur proprietario (Dual Kawase multi-pass) sfoca lo
      sfondo su una catena di texture a risoluzione dimezzata.
   3. Ogni elemento di vetro (card, pannelli...) viene disegnato
      come rounded-box SDF con: rifrazione sul bordo, dispersione
      cromatica RGB, frost, saturazione, rim light che segue il
      puntatore, ombra morbida e grana anti-banding.
   4. Il testo e i controlli restano DOM veri sopra il canvas.

   Cosa NON fa (limite fisico del WebGL): non legge i pixel del
   DOM. Per questo gli elementi che hanno contenuto reale che
   scorre sotto (navbar fluttuante, sidebar) restano con il loro
   backdrop-filter CSS.

   Rispetta l'accessibilità del sito: si spegne da solo con
   "Rimuovi Trasparenza", "Contrasto Elevato" e "Modalità
   minimale"; con "Riduci Movimento" congela lo sfondo.
   Se il browser non ha WebGL2 non fa nulla: il sito resta com'è.

   API:  CronoBlur.enable() / disable() / toggle()
         CronoBlur.enabled      (stato attuale)
         CronoBlur.set({refr:.8, disp:.4, ...})  (parametri)
         CronoBlur.add('.mio-selettore')         (altri elementi)
   ========================================================= */
(function () {
  'use strict';
  if (window.CronoBlur) return;

  var LS_KEY = 'crono-blur';
  var PERF_KEY = 'crono-blur-perf';
  var SELECTORS = ['[data-glass]', '.tool-card', '.panel', '.glass-card'];

  /* ---------- parametri (modificabili con CronoBlur.set) ---------- */
  var S = {
    passes: 4,      // livelli del blur Dual Kawase
    offset: 1.25,   // raggio blur
    refr: 0.5,      // forza rifrazione sul bordo
    disp: 0.22,     // dispersione cromatica
    sat: 1.35,      // saturazione del vetro
    frost: 0.05,    // velo bianco
    grain: 0.03,    // grana
    bevel: 20,      // larghezza del bordo rifrangente (px css)
    blurMix: 0.92,  // quanto sfocato vs nitido
    tintA: 0.52,    // quanto il vetro vira al colore della card (leggibilità testo)
    dprCap: 1.5,    // massimo pixel ratio
    scene: 0.5,     // scala della texture da sfocare
    aurora: 1       // intensità dello sfondo animato
  };

  var extraSelectors = [];
  var support = null;          // null = da verificare, true/false
  var userOn = true;
  var on = false;
  var cv = null, gl = null;
  var P = {};                  // programmi
  var quadVBO = null, triVBO = null;
  var sceneT = null, levels = [];
  var W = 2, H = 2, vpW = 2, vpH = 2, dpr = 1;
  var T = 0, last = 0, raf = 0, activeUntil = 0, manual = false;
  var els = [], elsDirty = true, elsTimer = 0;
  var mouse = { x: 0, y: 0, tx: 0, ty: 0, has: 0, th: 0 };
  var theme = null;
  var cache = null;

  /* =========================================================
     SHADER
     ========================================================= */
  var SCENE_GLSL = [
    'uniform vec2 uVp;',
    'uniform float uT;',
    'uniform vec3 uBg;',
    'uniform vec3 uOrb[4];',
    'uniform float uDark;',
    'uniform float uOrbA;',
    'float hash21(vec2 p){ p = fract(p * vec2(123.34, 456.21)); p += dot(p, p + 45.32); return fract(p.x * p.y); }',
    'vec3 scene(vec2 p){',
    '  float m = max(uVp.x, uVp.y);',
    '  vec3 col = uBg;',
    '  for (int i = 0; i < 4; i++){',
    '    float fi = float(i);',
    '    vec2 c = vec2(.5 + .42 * sin(uT * .055 * (1. + fi * .37) + fi * 1.9),',
    '                  .5 + .38 * cos(uT * .047 * (1. + fi * .29) + fi * 2.7)) * uVp;',
    '    float r = m * (.34 + .035 * fi + .04 * sin(uT * .2 + fi));',
    '    float d = length(p - c) / r;',
    '    col = mix(col, uOrb[i], exp(-d * d * 2.4) * uOrbA);',
    '  }',
    // struttura fine: reticolo di punti + righe diagonali, dà al vetro qualcosa da piegare
    '  vec2 f = fract(p / 22.) - .5;',
    '  float dots = smoothstep(.17, .08, length(f));',
    '  float dl = abs(fract((p.x + p.y) / 110.) - .5);',
    '  float diag = 1. - smoothstep(0., .008, dl);',
    '  float k = mix(-.05, .07, uDark);',
    '  col += k * (dots * .9 + diag * .6) * (.6 + .4 * sin(uT * .3 + p.x * .004));',
    '  return clamp(col, 0., 1.);',
    '}'
  ].join('\n');

  var VS_TRI = [
    '#version 300 es',
    'in vec2 a;',
    'void main(){ gl_Position = vec4(a, 0., 1.); }'
  ].join('\n');

  var FS_SCENE = [
    '#version 300 es',
    'precision highp float; precision highp sampler2D;',
    'out vec4 o;',
    'uniform vec2 uTarget;',
    SCENE_GLSL,
    'void main(){',
    '  vec2 p = vec2(gl_FragCoord.x, uTarget.y - gl_FragCoord.y) * (uVp / uTarget);',
    '  vec3 c = scene(p) + (hash21(gl_FragCoord.xy) - .5) / 255.;',
    '  o = vec4(c, 1.);',
    '}'
  ].join('\n');

  var FS_DOWN = [
    '#version 300 es',
    'precision highp float; precision highp sampler2D;',
    'out vec4 o;',
    'uniform sampler2D t; uniform vec2 uSrc; uniform vec2 uDst; uniform float uOff;',
    'void main(){',
    '  vec2 uv = gl_FragCoord.xy / uDst;',
    '  vec2 hp = uOff / uSrc;',
    '  vec4 s = texture(t, uv) * 4.;',
    '  s += texture(t, uv - hp);',
    '  s += texture(t, uv + hp);',
    '  s += texture(t, uv + vec2(hp.x, -hp.y));',
    '  s += texture(t, uv - vec2(hp.x, -hp.y));',
    '  o = s / 8.;',
    '}'
  ].join('\n');

  var FS_UP = [
    '#version 300 es',
    'precision highp float; precision highp sampler2D;',
    'out vec4 o;',
    'uniform sampler2D t; uniform vec2 uSrc; uniform vec2 uDst; uniform float uOff;',
    'void main(){',
    '  vec2 uv = gl_FragCoord.xy / uDst;',
    '  vec2 hp = uOff / uSrc;',
    '  vec4 s = texture(t, uv + vec2(-hp.x * 2., 0.));',
    '  s += texture(t, uv + vec2(-hp.x, hp.y)) * 2.;',
    '  s += texture(t, uv + vec2(0., hp.y * 2.));',
    '  s += texture(t, uv + vec2(hp.x, hp.y)) * 2.;',
    '  s += texture(t, uv + vec2(hp.x * 2., 0.));',
    '  s += texture(t, uv + vec2(hp.x, -hp.y)) * 2.;',
    '  s += texture(t, uv + vec2(0., -hp.y * 2.));',
    '  s += texture(t, uv + vec2(-hp.x, -hp.y)) * 2.;',
    '  o = s / 12.;',
    '}'
  ].join('\n');

  var VS_PANEL = [
    '#version 300 es',
    'in vec2 a;',
    'uniform vec4 uQuad; uniform vec2 uVp;',
    'out vec2 vPx;',
    'void main(){',
    '  vPx = uQuad.xy + a * uQuad.zw;',
    '  gl_Position = vec4(vPx.x / uVp.x * 2. - 1., 1. - vPx.y / uVp.y * 2., 0., 1.);',
    '}'
  ].join('\n');

  var FS_PANEL = [
    '#version 300 es',
    'precision highp float; precision highp sampler2D;',
    'in vec2 vPx; out vec4 o;',
    'uniform sampler2D uBlur;',
    'uniform vec2 uC, uH, uMouse;',
    'uniform float uR, uOp, uDpr, uBevel, uRefr, uDisp, uSat, uFrost, uGrain, uBlurMix, uTintA, uHasMouse;',
    'uniform vec3 uTint, uSh;',
    SCENE_GLSL,
    'float sdRB(vec2 p, vec2 b, float r){',
    '  vec2 q = abs(p) - b + r;',
    '  return length(max(q, 0.)) + min(max(q.x, q.y), 0.) - r;',
    '}',
    'vec3 blurAt(vec2 q){ return texture(uBlur, vec2(q.x / uVp.x, 1. - q.y / uVp.y)).rgb; }',
    'void main(){',
    '  vec2 p = vPx - uC;',
    '  float aa = 1. / uDpr;',
    '  float d = sdRB(p, uH, uR);',
    // ombra morbida
    '  float ds = sdRB(p - vec2(0., uSh.x), uH, uR);',
    '  float sa = (1. - smoothstep(-uSh.y * .25, uSh.y, ds)) * uSh.z;',
    '  float ga = 1. - smoothstep(-aa, aa, d);',
    '  vec3 glass = vec3(0.);',
    '  if (ga > .001){',
    '    float bevel = max(uBevel, 2.);',
    '    vec2 e = vec2(1., 0.);',
    '    vec2 n = vec2(sdRB(p + e.xy, uH, uR) - sdRB(p - e.xy, uH, uR),',
    '                  sdRB(p + e.yx, uH, uR) - sdRB(p - e.yx, uH, uR));',
    '    n /= max(length(n), 1e-4);',
    '    float x = clamp(1. + d / bevel, 0., 1.);',
    '    float bend = x * x * x;',
    '    vec2 off = -n * bend * uRefr * bevel;',
    '    float disp = uDisp * (.2 + .8 * bend);',
    '    vec2 pR = vPx + off * (1. + disp), pG = vPx + off, pB = vPx + off * (1. - disp);',
    '    vec3 sharpC = vec3(scene(pR).r, scene(pG).g, scene(pB).b);',
    '    vec3 blurC = vec3(blurAt(pR).r, blurAt(pG).g, blurAt(pB).b);',
    '    vec3 g = mix(sharpC, blurC, uBlurMix);',
    '    float lum = dot(g, vec3(.299, .587, .114));',
    '    g = mix(vec3(lum), g, uSat);',
    '    g = mix(g, uTint, uTintA);',
    '    g = mix(g, vec3(1.), uFrost * (1. - uDark * .6));',
    // luce: segue il puntatore, altrimenti dall'alto a sinistra
    '    vec2 L = uHasMouse > .01 ? normalize(uMouse - uC + 1e-3) : normalize(vec2(-.6, -.8));',
    '    L = normalize(mix(normalize(vec2(-.6, -.8)), L, uHasMouse));',
    '    float lit = dot(n, L);',
    '    float rim = 1. - smoothstep(0., 1.6, abs(d + .8));',
    '    float rimK = mix(1., .7, uDark);',
    '    g += rim * (.14 + .55 * max(lit, 0.) + .16 * max(-lit, 0.)) * rimK;',
    '    g += bend * (.08 * max(lit, 0.) + .025) * rimK;',
    '    float big = max(uH.x, uH.y);',
    '    vec2 hl = p / max(uH, vec2(1.));',
    '    g += .05 * smoothstep(1.1, -.2, length(hl - vec2(-.55, -.65))) * rimK;',
    '    float sw = dot(p, normalize(vec2(1., -.6)));',
    '    float ph = sin(uT * .35) * big * 1.2;',
    '    g += .04 * exp(-pow((sw - ph) / (.35 * big + 40.), 2.)) * (1. - bend * .5) * rimK;',
    '    g += (hash21(gl_FragCoord.xy + fract(uT * 7.) * 137.) - .5) * uGrain;',
    '    glass = clamp(g, 0., 1.);',
    '  }',
    '  float a = (ga + sa * (1. - ga)) * uOp;',
    '  o = vec4(glass * ga * uOp, a);',   // premoltiplicato
    '}'
  ].join('\n');

  /* =========================================================
     UTIL WEBGL
     ========================================================= */
  function compile(type, src) {
    var s = gl.createShader(type);
    gl.shaderSource(s, src);
    gl.compileShader(s);
    if (!gl.getShaderParameter(s, gl.COMPILE_STATUS)) {
      throw new Error(gl.getShaderInfoLog(s) || 'shader');
    }
    return s;
  }

  function program(vs, fs) {
    var p = gl.createProgram();
    gl.attachShader(p, compile(gl.VERTEX_SHADER, vs));
    gl.attachShader(p, compile(gl.FRAGMENT_SHADER, fs));
    gl.bindAttribLocation(p, 0, 'a');
    gl.linkProgram(p);
    if (!gl.getProgramParameter(p, gl.LINK_STATUS)) {
      throw new Error(gl.getProgramInfoLog(p) || 'link');
    }
    var u = {};
    var n = gl.getProgramParameter(p, gl.ACTIVE_UNIFORMS);
    for (var i = 0; i < n; i++) {
      var info = gl.getActiveUniform(p, i);
      u[info.name.replace(/\[0\]$/, '')] = gl.getUniformLocation(p, info.name);
    }
    return { p: p, u: u };
  }

  function makeTex(w, h) {
    var t = gl.createTexture();
    gl.bindTexture(gl.TEXTURE_2D, t);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.LINEAR);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.LINEAR);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
    gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA8, w, h, 0, gl.RGBA, gl.UNSIGNED_BYTE, null);
    return t;
  }

  function makeTarget(w, h) {
    var t = makeTex(w, h);
    var f = gl.createFramebuffer();
    gl.bindFramebuffer(gl.FRAMEBUFFER, f);
    gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.COLOR_ATTACHMENT0, gl.TEXTURE_2D, t, 0);
    if (gl.checkFramebufferStatus(gl.FRAMEBUFFER) !== gl.FRAMEBUFFER_COMPLETE) {
      throw new Error('framebuffer');
    }
    return { t: t, f: f, w: w, h: h };
  }

  function freeTarget(r) {
    if (!r) return;
    gl.deleteTexture(r.t);
    gl.deleteFramebuffer(r.f);
  }

  function buildTargets() {
    freeTarget(sceneT);
    levels.forEach(freeTarget);
    levels = [];
    var sw = Math.max(2, Math.round(W * S.scene));
    var sh = Math.max(2, Math.round(H * S.scene));
    sceneT = makeTarget(sw, sh);
    var w = sw, h = sh;
    for (var i = 0; i < 8; i++) {
      w = Math.max(1, w >> 1);
      h = Math.max(1, h >> 1);
      levels.push(makeTarget(w, h));
      if (w <= 2 || h <= 2) break;
    }
    gl.bindFramebuffer(gl.FRAMEBUFFER, null);
  }

  function initGL() {
    if (support === false) return false;
    if (gl) return true;
    try {
      cv = document.createElement('canvas');
      cv.id = 'cronoblur';
      cv.setAttribute('aria-hidden', 'true');
      gl = cv.getContext('webgl2', {
        antialias: false, alpha: false, depth: false, stencil: false,
        preserveDrawingBuffer: false, powerPreference: 'default'
      });
      if (!gl) throw new Error('no webgl2');
      P.scene = program(VS_TRI, FS_SCENE);
      P.down = program(VS_TRI, FS_DOWN);
      P.up = program(VS_TRI, FS_UP);
      P.panel = program(VS_PANEL, FS_PANEL);
      triVBO = gl.createBuffer();
      gl.bindBuffer(gl.ARRAY_BUFFER, triVBO);
      gl.bufferData(gl.ARRAY_BUFFER, new Float32Array([-1, -1, 3, -1, -1, 3]), gl.STATIC_DRAW);
      quadVBO = gl.createBuffer();
      gl.bindBuffer(gl.ARRAY_BUFFER, quadVBO);
      gl.bufferData(gl.ARRAY_BUFFER, new Float32Array([0, 0, 1, 0, 0, 1, 1, 0, 1, 1, 0, 1]), gl.STATIC_DRAW);
      gl.enableVertexAttribArray(0);
      cv.addEventListener('webglcontextlost', function (e) {
        e.preventDefault();
        support = false;
        disable('lost');
      });
      document.body.appendChild(cv);
      support = true;
      return true;
    } catch (err) {
      support = false;
      gl = null;
      if (cv && cv.parentNode) cv.parentNode.removeChild(cv);
      cv = null;
      if (window.console) console.info('[CronoBlur] disattivato:', err && err.message);
      return false;
    }
  }

  /* =========================================================
     TEMA
     ========================================================= */
  function probe(prop, value) {
    var d = document.createElement('div');
    d.style.cssText = 'position:fixed;left:-9999px;top:0;width:1px;height:1px;transition:none;';
    d.style[prop] = value;
    document.body.appendChild(d);
    var out = getComputedStyle(d)[prop];
    d.remove();
    return out;
  }

  function parseColor(s) {
    var m = (s || '').match(/[\d.]+/g);
    if (!m || m.length < 3) return null;
    return [+m[0] / 255, +m[1] / 255, +m[2] / 255, m[3] === undefined ? 1 : +m[3]];
  }

  function rgb2hsl(c) {
    var r = c[0], g = c[1], b = c[2];
    var mx = Math.max(r, g, b), mn = Math.min(r, g, b);
    var h = 0, s = 0, l = (mx + mn) / 2;
    if (mx !== mn) {
      var d = mx - mn;
      s = l > 0.5 ? d / (2 - mx - mn) : d / (mx + mn);
      if (mx === r) h = (g - b) / d + (g < b ? 6 : 0);
      else if (mx === g) h = (b - r) / d + 2;
      else h = (r - g) / d + 4;
      h /= 6;
    }
    return [h, s, l];
  }

  function hsl2rgb(h, s, l) {
    h = ((h % 1) + 1) % 1;
    function f(n) {
      var k = (n + h * 12) % 12;
      var a = s * Math.min(l, 1 - l);
      return l - a * Math.max(-1, Math.min(k - 3, 9 - k, 1));
    }
    return [f(0), f(8), f(4)];
  }

  function lumOf(c) { return 0.2126 * c[0] + 0.7152 * c[1] + 0.0722 * c[2]; }

  function readTheme() {
    var root = document.documentElement;
    var had = root.classList.contains('cb-on');
    root.classList.remove('cb-on');

    var bg = parseColor(probe('backgroundColor', 'var(--bg-body, #f2f2f7)'));
    if (!bg || bg[3] < 0.5) bg = parseColor(getComputedStyle(document.body).backgroundColor);
    if (!bg || bg[3] < 0.5) bg = [0.95, 0.95, 0.97, 1];

    var tint = null;
    var first = els[0];
    if (first) tint = parseColor(getComputedStyle(first).backgroundColor);
    if (!tint || tint[3] < 0.5) tint = parseColor(probe('backgroundColor', 'var(--bg-card, var(--bg-surface, #fff))'));
    if (!tint || tint[3] < 0.5) tint = [1, 1, 1, 1];

    var accent = parseColor(probe('color', 'var(--accent, #007aff)')) || [0, 0.48, 1, 1];

    if (had) root.classList.add('cb-on');

    var dark = lumOf(bg) < 0.45;
    var hsl = rgb2hsl(accent);
    var sat = Math.max(0.55, Math.min(0.95, hsl[1] * 0.9 + 0.1));
    var lig = dark ? 0.45 : 0.74;
    var hues = [hsl[0], hsl[0] + 0.12, hsl[0] - 0.1, hsl[0] + 0.45];
    var orb = [];
    for (var i = 0; i < 4; i++) {
      var c = hsl2rgb(hues[i], sat, lig + (i === 3 ? (dark ? 0.05 : -0.04) : 0));
      orb.push(c[0], c[1], c[2]);
    }
    theme = {
      bg: bg.slice(0, 3),
      tint: tint.slice(0, 3),
      dark: dark ? 1 : 0,
      orb: new Float32Array(orb),
      orbA: dark ? 0.52 : 0.66
    };
    if (dark) { document.documentElement.style.setProperty('--cb-dark', '1'); }
    else { document.documentElement.style.removeProperty('--cb-dark'); }
  }

  /* =========================================================
     ELEMENTI DI VETRO
     ========================================================= */
  function allSelectors() { return SELECTORS.concat(extraSelectors); }

  function refreshEls() {
    elsDirty = false;
    els = Array.prototype.slice.call(document.querySelectorAll(allSelectors().join(',')));
  }

  function injectCSS() {
    if (document.getElementById('cronoblur-css')) return;
    var sel = allSelectors().join(',');
    var st = document.createElement('style');
    st.id = 'cronoblur-css';
    st.textContent = [
      'canvas#cronoblur{position:fixed;left:0;top:0;width:100%;height:100vh;height:100lvh;z-index:-1;pointer-events:none;display:block;}',
      'html.cb-on{background:var(--bg-body,#000);}',
      'html.cb-on body{background:transparent !important;}',
      'html.cb-on :is(' + sel + '){background:transparent !important;background-image:none !important;',
      '  box-shadow:none !important;backdrop-filter:none !important;-webkit-backdrop-filter:none !important;}',
      'html.cb-on body:not(.show-borders) :is(' + sel + '){border-color:transparent !important;}',
      // i titoli grigio-chiaro a gradiente sparivano sopra l'aurora: stesso gradiente, ma con i colori del testo del tema
      'html.cb-on :is(.home-hero .hero h1,.page h1,.converti-main h1){',
      '  background:linear-gradient(120deg,var(--text-main,var(--text-primary,#111)) 10%,var(--text-sub,var(--text-secondary,#444)) 90%) !important;',
      '  -webkit-background-clip:text !important;background-clip:text !important;-webkit-text-fill-color:transparent !important;}',
      // la pillola della navbar resta backdrop-filter (ci scorre sotto contenuto vero):
      // le diamo solo i riflessi interni per farla convivere con lo sfondo
      'html.cb-on .nav-pill{box-shadow:inset 0 1px 0 rgba(255,255,255,.35),inset 0 -1px 0 rgba(255,255,255,.08),',
      '  var(--nav-shadow,0 10px 34px rgba(0,0,0,.16));}'
    ].join('\n');
    document.head.appendChild(st);
  }

  /* info per elemento: opacità cumulativa + rettangolo di clip degli antenati */
  function ancestorInfo(el) {
    var body = document.body;
    if (!el || el === document.documentElement) {
      return { op: 1, clip: [0, 0, vpW, vpH] };
    }
    var hit = cache.get(el);
    if (hit) return hit;
    var par = ancestorInfo(el.parentElement);
    var cs = getComputedStyle(el);
    var op = par.op * (parseFloat(cs.opacity) || 0);
    var clip = par.clip;
    if (el !== body && (cs.overflowX !== 'visible' || cs.overflowY !== 'visible')) {
      var r = el.getBoundingClientRect();
      clip = [Math.max(clip[0], r.left), Math.max(clip[1], r.top), Math.min(clip[2], r.right), Math.min(clip[3], r.bottom)];
    }
    var out = { op: op, clip: clip };
    cache.set(el, out);
    return out;
  }

  function collect() {
    var list = [];
    cache = new Map();
    for (var i = 0; i < els.length; i++) {
      var el = els[i];
      if (!el.isConnected) { elsDirty = true; continue; }
      var r = el.getBoundingClientRect();
      if (r.width < 4 || r.height < 4) continue;
      if (r.bottom < -60 || r.top > vpH + 60 || r.right < -60 || r.left > vpW + 60) continue;
      var cs = getComputedStyle(el);
      if (cs.visibility === 'hidden' || cs.display === 'none') continue;
      var pi = ancestorInfo(el.parentElement);
      var op = pi.op * (parseFloat(cs.opacity) || 0);
      if (op < 0.01) continue;
      var c = pi.clip;
      var cx0 = Math.max(c[0], 0), cy0 = Math.max(c[1], 0), cx1 = Math.min(c[2], vpW), cy1 = Math.min(c[3], vpH);
      if (cx1 - cx0 < 1 || cy1 - cy0 < 1) continue;
      var rs = cs.borderTopLeftRadius || '0px';
      var rad = parseFloat(rs) || 0;
      if (rs.indexOf('%') > -1) rad = rad * Math.min(r.width, r.height) / 100;
      rad = Math.min(rad, r.width / 2, r.height / 2);
      list.push({ r: r, rad: rad, op: op, clip: [cx0, cy0, cx1, cy1] });
    }
    return list;
  }

  /* =========================================================
     RENDER
     ========================================================= */
  function setSceneUniforms(u) {
    gl.uniform2f(u.uVp, vpW, vpH);
    gl.uniform1f(u.uT, T);
    gl.uniform3f(u.uBg, theme.bg[0], theme.bg[1], theme.bg[2]);
    gl.uniform3fv(u.uOrb, theme.orb);
    gl.uniform1f(u.uDark, theme.dark);
    gl.uniform1f(u.uOrbA, theme.orbA * S.aurora);
  }

  function blitPass(prog, src, dst, srcW, srcH) {
    gl.useProgram(prog.p);
    gl.bindFramebuffer(gl.FRAMEBUFFER, dst.f);
    gl.viewport(0, 0, dst.w, dst.h);
    gl.activeTexture(gl.TEXTURE0);
    gl.bindTexture(gl.TEXTURE_2D, src);
    gl.uniform1i(prog.u.t, 0);
    gl.uniform2f(prog.u.uSrc, srcW, srcH);
    gl.uniform2f(prog.u.uDst, dst.w, dst.h);
    gl.uniform1f(prog.u.uOff, S.offset);
    gl.drawArrays(gl.TRIANGLES, 0, 3);
  }

  function render() {
    if (!gl || !theme) return;
    var u;

    gl.disable(gl.BLEND);
    gl.disable(gl.SCISSOR_TEST);
    gl.bindBuffer(gl.ARRAY_BUFFER, triVBO);
    gl.vertexAttribPointer(0, 2, gl.FLOAT, false, 0, 0);

    // 1) sfondo -> texture ridotta
    gl.useProgram(P.scene.p);
    u = P.scene.u;
    setSceneUniforms(u);
    gl.bindFramebuffer(gl.FRAMEBUFFER, sceneT.f);
    gl.viewport(0, 0, sceneT.w, sceneT.h);
    gl.uniform2f(u.uTarget, sceneT.w, sceneT.h);
    gl.drawArrays(gl.TRIANGLES, 0, 3);

    // 2) blur Dual Kawase
    var n = Math.max(1, Math.min(S.passes | 0, levels.length));
    var src = sceneT.t, sw = sceneT.w, sh = sceneT.h;
    for (var i = 0; i < n; i++) {
      blitPass(P.down, src, levels[i], sw, sh);
      src = levels[i].t; sw = levels[i].w; sh = levels[i].h;
    }
    for (var j = n - 1; j > 0; j--) {
      blitPass(P.up, levels[j].t, levels[j - 1], levels[j].w, levels[j].h);
    }

    // 3) sfondo nitido a piena risoluzione
    gl.bindFramebuffer(gl.FRAMEBUFFER, null);
    gl.viewport(0, 0, W, H);
    gl.useProgram(P.scene.p);
    u = P.scene.u;
    setSceneUniforms(u);
    gl.uniform2f(u.uTarget, W, H);
    gl.drawArrays(gl.TRIANGLES, 0, 3);

    // 4) pannelli di vetro
    var list = collect();
    if (!list.length) return;
    gl.useProgram(P.panel.p);
    u = P.panel.u;
    setSceneUniforms(u);
    gl.bindBuffer(gl.ARRAY_BUFFER, quadVBO);
    gl.vertexAttribPointer(0, 2, gl.FLOAT, false, 0, 0);
    gl.activeTexture(gl.TEXTURE0);
    gl.bindTexture(gl.TEXTURE_2D, levels[0].t);
    gl.uniform1i(u.uBlur, 0);
    gl.uniform1f(u.uDpr, dpr);
    gl.uniform1f(u.uBevel, S.bevel);
    gl.uniform1f(u.uRefr, S.refr);
    gl.uniform1f(u.uDisp, S.disp);
    gl.uniform1f(u.uSat, S.sat);
    gl.uniform1f(u.uFrost, S.frost);
    gl.uniform1f(u.uGrain, S.grain);
    gl.uniform1f(u.uBlurMix, S.blurMix);
    gl.uniform1f(u.uTintA, S.tintA);
    gl.uniform3f(u.uTint, theme.tint[0], theme.tint[1], theme.tint[2]);
    gl.uniform3f(u.uSh, 10, 30, theme.dark ? 0.42 : 0.16);
    gl.uniform2f(u.uMouse, mouse.x, mouse.y);
    gl.uniform1f(u.uHasMouse, mouse.has);

    gl.enable(gl.BLEND);
    gl.blendFunc(gl.ONE, gl.ONE_MINUS_SRC_ALPHA);
    gl.enable(gl.SCISSOR_TEST);

    var M = 46;
    for (var k = 0; k < list.length; k++) {
      var p = list[k], r = p.r;
      gl.scissor(
        Math.floor(p.clip[0] * dpr), Math.floor(H - p.clip[3] * dpr),
        Math.ceil((p.clip[2] - p.clip[0]) * dpr), Math.ceil((p.clip[3] - p.clip[1]) * dpr)
      );
      gl.uniform4f(u.uQuad, r.left - M, r.top - M, r.width + M * 2, r.height + M * 2);
      gl.uniform2f(u.uC, r.left + r.width / 2, r.top + r.height / 2);
      gl.uniform2f(u.uH, r.width / 2, r.height / 2);
      gl.uniform1f(u.uR, p.rad);
      gl.uniform1f(u.uOp, p.op);
      gl.drawArrays(gl.TRIANGLES, 0, 6);
    }
    gl.disable(gl.SCISSOR_TEST);
    gl.disable(gl.BLEND);
  }

  /* =========================================================
     LOOP, QUALITÀ, RESIZE
     ========================================================= */
  function isFrozen() {
    return manual ||
      (window.matchMedia && matchMedia('(prefers-reduced-motion: reduce)').matches) ||
      document.body.classList.contains('reduce-motion');
  }

  function resize(force) {
    if (!cv) return;
    var w = cv.clientWidth || document.documentElement.clientWidth;
    var h = cv.clientHeight || window.innerHeight;
    var d = Math.min(window.devicePixelRatio || 1, S.dprCap);
    var nW = Math.max(2, Math.round(w * d)), nH = Math.max(2, Math.round(h * d));
    if (!force && nW === W && nH === H && d === dpr) return;
    vpW = w; vpH = h; dpr = d; W = nW; H = nH;
    cv.width = W; cv.height = H;
    try { buildTargets(); } catch (e) { support = false; disable('fbo'); }
  }

  var gAcc = 0, gN = 0, gWarm = 70;
  function governor(dt) {
    if (gWarm > 0) { gWarm--; return; }
    gAcc += dt; gN++;
    if (gN < 90) return;
    var avg = gAcc / gN;
    gAcc = 0; gN = 0;
    if (avg <= 0.026) return;
    if (S.passes > 3) S.passes--;
    else if (S.dprCap > 1) { S.dprCap = 1; resize(true); }
    else if (S.scene > 0.36) { S.scene = 0.36; resize(true); }
    else {
      try { sessionStorage.setItem(PERF_KEY, '1'); } catch (e) {}
      disable('perf');
    }
  }

  function frame(now) {
    raf = 0;
    if (!on || document.hidden || manual) return;
    var dt = Math.min(0.1, (now - last) / 1000);
    last = now;
    var frozen = isFrozen();
    if (!frozen) T += dt;
    mouse.x += (mouse.tx - mouse.x) * 0.14;
    mouse.y += (mouse.ty - mouse.y) * 0.14;
    mouse.has += (mouse.th - mouse.has) * 0.08;
    if (elsDirty) refreshEls();
    try { render(); } catch (e) { support = false; disable('render'); return; }
    if (!frozen) governor(dt);
    var again = !frozen || now < activeUntil;
    tintBars(now, !again);
    if (again) schedule();
  }

  /* Safari (iOS 26) colora barra di stato, Dynamic Island e barre fluttuanti con lo
     sfondo di <html>: gli diamo il colore vero del bordo alto dell'aurora, così non
     compare una fascia nera o di un altro colore. */
  var tintAt = 0;
  function tintBars(now, force) {
    if (!force && now - tintAt < 400) return;
    tintAt = now;
    var px = new Uint8Array(4), sum = [0, 0, 0], n = 5;
    gl.bindFramebuffer(gl.FRAMEBUFFER, null);
    for (var i = 0; i < n; i++) {
      gl.readPixels(Math.floor(W * (i + 0.5) / n), H - 2, 1, 1, gl.RGBA, gl.UNSIGNED_BYTE, px);
      sum[0] += px[0]; sum[1] += px[1]; sum[2] += px[2];
    }
    setBarColor('rgb(' + Math.round(sum[0] / n) + ',' + Math.round(sum[1] / n) + ',' + Math.round(sum[2] / n) + ')');
  }

  function setBarColor(color) {
    document.documentElement.style.backgroundColor = color;
    var meta = document.querySelector('meta[name="theme-color"]');   // Safari fino a iOS 18
    if (!meta) {
      meta = document.createElement('meta');
      meta.name = 'theme-color';
      document.head.appendChild(meta);
    }
    if (color) meta.content = color; else meta.remove();
  }

  function schedule() {
    if (raf || !on || manual) return;
    raf = requestAnimationFrame(frame);
  }

  function kick(ms) {
    activeUntil = performance.now() + (ms || 1400);
    last = performance.now();
    schedule();
  }

  /* =========================================================
     ENABLE / DISABLE / SYNC
     ========================================================= */
  function a11yOff() {
    var c = document.body.classList;
    return c.contains('no-transparency') || c.contains('old-design-mode') ||
           c.contains('high-contrast') || c.contains('acc-force-solid');
  }

  function perfOff() {
    try { return sessionStorage.getItem(PERF_KEY) === '1'; } catch (e) { return false; }
  }

  function syncToggleUI() {
    var v = userOn && support !== false;   // la scelta salvata, anche se qui l'effetto è sospeso
    var boxes = document.querySelectorAll('[data-cb-toggle] input');
    for (var i = 0; i < boxes.length; i++) boxes[i].checked = v;
  }

  function enableNow() {
    if (on) return true;
    if (!initGL()) return false;
    injectCSS();
    refreshEls();
    cv.style.display = 'block';
    on = true;
    gWarm = 70;
    readTheme();
    document.documentElement.classList.add('cb-on');
    resize(true);
    if (!on) return false;
    kick(1600);
    syncToggleUI();
    return true;
  }

  function disable(reason) {
    if (!on) return;
    on = false;
    if (raf) { cancelAnimationFrame(raf); raf = 0; }
    document.documentElement.classList.remove('cb-on');
    setBarColor('');
    if (cv) cv.style.display = 'none';
    syncToggleUI();
    if (window.console && reason) console.info('[CronoBlur] spento:', reason);
  }

  /* ---------------------------------------------------------
     iPhone e iPad: Safari non disegna i livelli fissi dietro le sue barre (lì resta
     una fascia di colore pieno). Qui l'aurora diventa lo sfondo della pagina stessa,
     che Safari porta fino ai bordi. Il bordo di ogni "piastrella" è il colore di base,
     così non si vedono stacchi né in cima né in fondo.
     --------------------------------------------------------- */
  var IOS = !!(window.CSS && CSS.supports && CSS.supports('-webkit-touch-callout', 'none'));

  function paintPage(want) {
    var root = document.documentElement;
    if (!want) {
      if (!root.classList.contains('cb-page')) return;
      root.classList.remove('cb-page');
      ['background-color', 'background-image', 'background-size'].forEach(function (p) { root.style.removeProperty(p); });
      setBarColor('');
      return;
    }
    injectPageCSS();
    readTheme();
    var rgba = function (r, g, b, a) { return 'rgba(' + Math.round(r) + ',' + Math.round(g) + ',' + Math.round(b) + ',' + a.toFixed(2) + ')'; };
    var o = theme.orb, bg = theme.bg;
    // base appena tinta del primo colore dell'aurora: mai un nero piatto
    var mix = theme.dark ? 0.10 : 0.14;
    var base = [0, 1, 2].map(function (i) { return (bg[i] * (1 - mix) + o[i] * mix) * 255; });
    var orb = function (i, x, y, ry, rx) {
      var c = [o[i * 3] * 255, o[i * 3 + 1] * 255, o[i * 3 + 2] * 255];
      var at = function (a) { return rgba(c[0], c[1], c[2], a); };
      return 'radial-gradient(ellipse ' + rx + '% ' + ry + 'px at ' + x + '% ' + y + 'px, ' +
        at(theme.orbA) + ' 0%, ' + at(theme.orbA * 0.55) + ' 45%, ' + at(0) + ' 100%)';
    };
    var dot = theme.dark ? 'rgba(255,255,255,.07)' : 'rgba(0,0,0,.06)';
    var color = rgba(base[0], base[1], base[2], 1);
    root.classList.add('cb-page');
    root.style.setProperty('background-image', [
      'radial-gradient(circle, ' + dot + ' 1.5px, transparent 2px)',
      orb(0, 4, 430, 360, 85), orb(1, 100, 360, 300, 75), orb(3, 78, 900, 420, 90), orb(2, 12, 1140, 330, 95)
    ].join(','), 'important');
    root.style.setProperty('background-size', '24px 24px, 100% 1500px, 100% 1500px, 100% 1500px, 100% 1500px', 'important');
    setBarColor(color);
  }

  function injectPageCSS() {
    if (document.getElementById('cronoblur-page-css')) return;
    var st = document.createElement('style');
    st.id = 'cronoblur-page-css';
    st.textContent = [
      'html.cb-page body{background:transparent !important;}',
      'html.cb-page :is(.home-hero .hero h1,.page h1,.converti-main h1){',
      '  background:linear-gradient(120deg,var(--text-main,var(--text-primary,#111)) 10%,var(--text-sub,var(--text-secondary,#444)) 90%) !important;',
      '  -webkit-background-clip:text !important;background-clip:text !important;-webkit-text-fill-color:transparent !important;}'
    ].join('\n');
    document.head.appendChild(st);
  }

  function sync() {
    var want = userOn && support !== false && !a11yOff() && !perfOff();
    if (IOS) { paintPage(userOn && !a11yOff()); return; }
    if (want && !on) enableNow();
    else if (!want && on) disable('sync');
  }

  /* =========================================================
     EVENTI
     ========================================================= */
  function bind() {
    window.addEventListener('resize', function () { if (on) { resize(); kick(); } }, { passive: true });
    window.addEventListener('scroll', function () { if (on) kick(500); }, { passive: true });
    window.addEventListener('pointermove', function (e) {
      mouse.tx = e.clientX; mouse.ty = e.clientY; mouse.th = 1;
      if (!mouse.x && !mouse.y) { mouse.x = e.clientX; mouse.y = e.clientY; }
      if (on && isFrozen()) kick(600);
    }, { passive: true });
    document.documentElement.addEventListener('mouseleave', function () { mouse.th = 0; });
    document.addEventListener('visibilitychange', function () {
      gWarm = 70; gAcc = 0; gN = 0;
      if (!document.hidden && on) kick(800);
    });
    document.addEventListener('transitionrun', function () { if (on) kick(1200); }, true);
    document.addEventListener('animationstart', function () { if (on) kick(1600); }, true);

    new MutationObserver(function () { sync(); if (on) { readTheme(); kick(); } })
      .observe(document.body, { attributes: true, attributeFilter: ['class'] });
    new MutationObserver(function () { if (IOS) sync(); else if (on) { readTheme(); kick(); } })
      .observe(document.documentElement, { attributes: true, attributeFilter: ['data-theme'] });
    new MutationObserver(function () {
      elsDirty = true;
      clearTimeout(elsTimer);
      elsTimer = setTimeout(function () { if (on) kick(600); }, 120);
    }).observe(document.body, { childList: true, subtree: true });
  }

  /* =========================================================
     API PUBBLICA
     ========================================================= */
  var api = {
    enable: function () {
      userOn = true;
      try { localStorage.setItem(LS_KEY, 'on'); sessionStorage.removeItem(PERF_KEY); } catch (e) {}
      sync();
      syncToggleUI();
      return on;
    },
    disable: function () {
      userOn = false;
      try { localStorage.setItem(LS_KEY, 'off'); } catch (e) {}
      sync();
      syncToggleUI();
      return on;
    },
    toggle: function () { return userOn ? api.disable() : api.enable(); },
    syncUI: syncToggleUI,
    set: function (o) {
      for (var k in o) if (Object.prototype.hasOwnProperty.call(S, k)) S[k] = o[k];
      if (on) { if ('scene' in o || 'dprCap' in o) resize(true); kick(); }
    },
    add: function (sel) {
      extraSelectors.push(sel);
      var old = document.getElementById('cronoblur-css');
      if (old) old.remove();
      injectCSS();
      elsDirty = true;
      if (on) kick();
    },
    // rende un solo fotogramma a tempo fisso (test, screenshot, riduzione movimento)
    freeze: function (t) {
      if (!on) return false;
      manual = true;
      if (raf) { cancelAnimationFrame(raf); raf = 0; }
      T = t || 0;
      mouse.has = mouse.th = 0;
      refreshEls();
      readTheme();
      resize(true);
      render();
      return true;
    },
    unfreeze: function () { manual = false; kick(); },
    info: function () {
      return { on: on, support: support, panels: collect().length, W: W, H: H, dpr: dpr, passes: S.passes };
    }
  };
  Object.defineProperty(api, 'enabled', { get: function () { return on; } });
  Object.defineProperty(api, 'supported', { get: function () { return support !== false; } });
  window.CronoBlur = api;

  /* =========================================================
     AVVIO
     ========================================================= */
  function start() {
    bind();
    sync();
    syncToggleUI();
    window.addEventListener('pageshow', function (e) {
      if (!e.persisted) return;
      sync();
      syncToggleUI();
    });
    window.dispatchEvent(new Event('crono-blur-ready'));
  }

  if (document.body) start();
  else document.addEventListener('DOMContentLoaded', start);
})();

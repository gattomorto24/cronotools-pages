/* =========================================================
   Universal Navbar Component — CronoTools 6.0
   - FULL ACCESSIBILITY SUITE INTEGRATION
   - CRONOGLASS DESIGN
   - COMPLETE THEME GRID (GOLD & CYBER INCLUDED)
   - DYNAMIC & LEGACY SUPPORT
   ========================================================= */

/* Cartella in cui è pubblicato il sito (es. "/cronotools-pages/"): i link partono da lì. */
const CRONO_ROOT = document.currentScript ? new URL('../', document.currentScript.src).pathname : '/';

class GlobalNavbar extends HTMLElement {

    connectedCallback() {
        this.render();
        // Listen for local toggles to update UI instantly without full reload if possible
        // but render() is safest for ensuring checkbox state
    }

    render() {
        // --- GATHER STATE ---

        // Lo stato degli interruttori lo scrivono UI.syncToggles() e CronoBlur, dal vivo

        // --- MENU CONTENT DEFINITIONS ---
        
        // 1. LEFT MENU (NAVIGATION)
        const menuLeftContent = `
            <a href="${CRONO_ROOT}index.html" class="dyn-link">🏠 Home</a>
            <a href="${CRONO_ROOT}strumenti/index.html" class="dyn-link">🧰 Strumenti</a>
            <a href="${CRONO_ROOT}converti/index.html" class="dyn-link">🔄 Converti</a>
            <a href="${CRONO_ROOT}filtri/index.html" class="dyn-link">🎨 Filtri</a>
            <a href="${CRONO_ROOT}crop-immagini/index.html" class="dyn-link">✂️ Ritaglia</a>
            <a href="${CRONO_ROOT}ridimensiona/index.html" class="dyn-link">📐 Ridimensiona</a>
            <a href="${CRONO_ROOT}taglia-video/index.html" class="dyn-link">🎬 Taglia Video</a>
            <a href="${CRONO_ROOT}guida-motozappa/index.html" class="dyn-link">🌱 Guida motozappa</a>
            <a href="${CRONO_ROOT}Terms/index.html" class="dyn-link">📄 Termini</a>
            <a href="${CRONO_ROOT}FAQ/index.html" class="dyn-link">❓ FAQ</a>
            <div style="margin-top:20px;border-top:1px solid var(--border-light);padding-top:10px">
                <a href="${CRONO_ROOT}info/index.html" class="dyn-link">ℹ️ Info</a>
            </div>
        `;

        // 2. RIGHT MENU (SETTINGS & ACCESSIBILITY)
        const menuRightContent = `
            <!-- LANGUAGE SELECTOR -->
            <div style="margin:18px 0 10px 0;display:flex;align-items:center;gap:12px;">
              <span style="font-size:13px;font-weight:700;">Lingua</span>
              <select id="lang-switcher" style="padding:4px 10px;border-radius:8px;font-size:13px;">
                <option value="it">ITA</option>
                <option value="en">ENG</option>
              </select>
            </div>

            <!-- DESIGN: CronoGlass o Classico -->
            <div class="ios-toggle-wrapper" onclick="UI.toggleGlass()" style="border-color:var(--accent); background:var(--accent-dim);">
                <div style="display:flex; flex-direction:column;">
                    <span class="ios-toggle-label">CronoGlass</span>
                    <span data-glass-note style="font-size:11px;opacity:0.7;">Spento: design Classico</span>
                </div>
                <input type="checkbox" class="ios-toggle" data-pref="glass">
            </div>
            <div class="ios-toggle-wrapper glass-slider">
                <div style="display:flex; justify-content:space-between; gap:12px;">
                    <label class="ios-toggle-label" for="glass-opacity">Opacità del vetro</label>
                    <span class="ios-toggle-label" data-glass-value>30%</span>
                </div>
                <input type="range" id="glass-opacity" data-glass-opacity min="0" max="100" step="1" value="30" oninput="UI.setGlassOpacity(this.value)">
                <span style="font-size:11px;opacity:0.7;">Più è bassa, più si vede il contenuto sotto</span>
            </div>

            <!-- LAYOUT SECTION -->
            <h4 style="margin:20px 0 8px;font-size:12px;text-transform:uppercase;color:var(--text-secondary);letter-spacing:1px;font-weight:700;">Layout</h4>
            <div class="ios-toggle-wrapper" onclick="UI.toggleMinimal()">
                <span class="ios-toggle-label">Modalità minimale</span>
                <input type="checkbox" class="ios-toggle" data-pref="minimal">
            </div>
            <div class="ios-toggle-wrapper" onclick="UI.toggleBarPosition()">
                <div style="display:flex; flex-direction:column;">
                    <span class="ios-toggle-label">Barra in basso</span>
                    <span data-bar-note hidden style="font-size:11px;opacity:0.7;">Non disponibile in modalità minimale</span>
                </div>
                <input type="checkbox" class="ios-toggle" data-pref="bottom">
            </div>

            <!-- ACCESSIBILITY SECTION (FULL SUITE) -->
            <h4 style="margin:24px 0 8px;font-size:12px;text-transform:uppercase;color:var(--text-secondary);letter-spacing:1px;font-weight:700;">Accessibilità</h4>
            
            <div class="ios-toggle-wrapper" onclick="UI.toggleAccessibility('transparency')">
                <span class="ios-toggle-label">Rimuovi Trasparenza</span>
                <input type="checkbox" class="ios-toggle" data-pref="transparency">
            </div>
            
            <div class="ios-toggle-wrapper" onclick="UI.toggleAccessibility('borders')">
                <span class="ios-toggle-label">Mostra Bordi</span>
                <input type="checkbox" class="ios-toggle" data-pref="borders">
            </div>
            
            <div class="ios-toggle-wrapper" onclick="UI.toggleAccessibility('bold')">
                <span class="ios-toggle-label">Testo in Grassetto</span>
                <input type="checkbox" class="ios-toggle" data-pref="bold">
            </div>

            <div class="ios-toggle-wrapper" onclick="UI.toggleAccessibility('saturated')">
                <span class="ios-toggle-label">Colori Saturi</span>
                <input type="checkbox" class="ios-toggle" data-pref="saturated">
            </div>

            <div class="ios-toggle-wrapper" onclick="UI.toggleAccessibility('monochrome')">
                <span class="ios-toggle-label">Scala di Grigi (Focus)</span>
                <input type="checkbox" class="ios-toggle" data-pref="monochrome">
            </div>
            
            <div class="ios-toggle-wrapper" onclick="UI.toggleAccessibility('motion')">
                <span class="ios-toggle-label">Riduci Movimento</span>
                <input type="checkbox" class="ios-toggle" data-pref="motion">
            </div>
            
            <div class="ios-toggle-wrapper" onclick="UI.toggleAccessibility('contrast')">
                <span class="ios-toggle-label">Contrasto Elevato</span>
                <input type="checkbox" class="ios-toggle" data-pref="contrast">
            </div>

            <!-- THEME GRID -->
            <h4 style="margin:24px 0 8px;font-size:12px;text-transform:uppercase;color:var(--text-secondary);letter-spacing:1px;font-weight:700;">Temi</h4>
            <div style="display:grid;grid-template-columns:1fr 1fr;gap:10px; padding-bottom: 20px;">
                <button class="menu-item theme-chip" data-theme="light" onclick="UI.setTheme('light')">Light</button>
                <button class="menu-item theme-chip" data-theme="dark" onclick="UI.setTheme('dark')">Dark</button>
                <button class="menu-item theme-chip" data-theme="gold" onclick="UI.setTheme('gold')">Gold</button>
                <button class="menu-item theme-chip" data-theme="cyber" onclick="UI.setTheme('cyber')">Cyber</button>
                <button class="menu-item theme-chip" data-theme="midnight" onclick="UI.setTheme('midnight')">Midnight</button>
                <button class="menu-item theme-chip" data-theme="slate" onclick="UI.setTheme('slate')">Slate</button>
                <button class="menu-item theme-chip" data-theme="forest" onclick="UI.setTheme('forest')">Forest</button>
                <button class="menu-item theme-chip" data-theme="sunset" onclick="UI.setTheme('sunset')">Sunset</button>
                <button class="menu-item theme-chip" data-theme="ocean" onclick="UI.setTheme('ocean')">Ocean</button>
                <button class="menu-item theme-chip" data-theme="latte" onclick="UI.setTheme('latte')">Latte</button>
                <button class="menu-item theme-chip" data-theme="graphite" onclick="UI.setTheme('graphite')">Graphite</button>
                <button class="menu-item theme-chip" data-theme="desert" onclick="UI.setTheme('desert')">Desert</button>
                <button class="menu-item theme-chip" data-theme="rose" onclick="UI.setTheme('rose')">Rose</button>
                <button class="menu-item theme-chip" data-theme="aurora" onclick="UI.setTheme('aurora')">Aurora</button>
                <button class="menu-item theme-chip" data-theme="solar" onclick="UI.setTheme('solar')">Solar</button>
                <button class="menu-item theme-chip" data-theme="cherry" onclick="UI.setTheme('cherry')">Cherry</button>
                <button class="menu-item theme-chip" data-theme="high-contrast" onclick="UI.setTheme('high-contrast')" style="grid-column:span 2;">High Contrast</button>
            </div>
        `;

        // CSS Inject for component-specific isolation (Shadow DOM simulation)
        const styles = `
            <style>
                #global-navbar .nav-center { display: flex !important; justify-content: center !important; flex-grow: 1 !important; width: auto !important; }
                #global-navbar .nav-brand-fixed { display: flex !important; align-items: center !important; gap: 10px !important; text-decoration: none !important; color: inherit !important; opacity: 1 !important; visibility: visible !important; }
                #global-navbar .logo-img { height: 28px; width: auto; object-fit: contain; }
            </style>
        `;

        // --- FINAL HTML ASSEMBLY ---
        this.innerHTML = `
        ${styles}
        <nav id="global-navbar">
            <div class="nav-pill" id="main-nav-pill">
                
                <!-- STANDARD CONTENT (Collapsed) -->
                <div class="nav-content-normal">
                    <button class="nav-btn" onclick="UI.toggleMenu('left')" aria-label="Menu">
                        <svg width="26" height="26" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.5" stroke-linecap="round"><line x1="3" y1="12" x2="21" y2="12"></line><line x1="3" y1="6" x2="21" y2="6"></line><line x1="3" y1="18" x2="21" y2="18"></line></svg>
                    </button>

                    <div class="nav-center">
                        <a href="${CRONO_ROOT}index.html" class="nav-brand-fixed">
                            <span class="brand-text" style="font-weight:800;font-size:19px;letter-spacing:-0.5px;">CronoTools</span>
                        </a>
                    </div>

                    <div style="display:flex;align-items:center;gap:6px;">
                        <button class="nav-btn" onclick="UI.toggleMenu('right')" aria-label="Impostazioni">
                             <svg width="26" height="26" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.5" stroke-linecap="round"><circle cx="12" cy="12" r="3"></circle><path d="M19.4 15a1.65 1.65 0 0 0 .33 1.82l.06.06a2 2 0 0 1 0 2.83 2 2 0 0 1-2.83 0l-.06-.06a1.65 1.65 0 0 0-1.82-.33 1.65 1.65 0 0 0-1 1.51V21a2 2 0 0 1-2 2 2 2 0 0 1-2-2v-.09A1.65 1.65 0 0 0 9 19.4a1.65 1.65 0 0 0-1.82.33l-.06.06a2 2 0 0 1-2.83 0 2 2 0 0 1 0-2.83l.06-.06a1.65 1.65 0 0 0 .33-1.82 1.65 1.65 0 0 0-1.51-1H3a2 2 0 0 1-2-2 2 2 0 0 1 2-2h.09A1.65 1.65 0 0 0 4.6 9a1.65 1.65 0 0 0-.33-1.82l-.06-.06a2 2 0 0 1 0-2.83 2 2 0 0 1 2.83 0l.06.06a1.65 1.65 0 0 0 1.82.33H9a1.65 1.65 0 0 0 1-1.51V3a2 2 0 0 1 2-2 2 2 0 0 1 2 2v.09a1.65 1.65 0 0 0 1 1.51 1.65 1.65 0 0 0 1.82-.33l.06-.06a2 2 0 0 1 2.83 0 2 2 0 0 1 0 2.83l-.06.06a1.65 1.65 0 0 0-.33 1.82V9a1.65 1.65 0 0 0 1.51 1H21a2 2 0 0 1 2 2 2 2 0 0 1-2 2h-.09a1.65 1.65 0 0 0-1.51 1z"></path></svg>
                        </button>
                    </div>
                </div>

                <!-- DYNAMIC EXPANDED CONTENT PLACEHOLDER -->
                <div class="dynamic-menu-content" id="dyn-menu-container"></div>
            </div>
        </nav>

        <!-- LEGACY SIDEBARS (Used if Minimal Mode is ON) -->
        <aside class="sidebar" id="sidebar-left">
            <div class="sidebar-header">
                <span class="sidebar-title">Menu</span>
                <button class="nav-btn" onclick="UI.closeSidebars()">✕</button>
            </div>
            <div class="sidebar-content">
                ${menuLeftContent.replace(/dyn-link/g, 'menu-item')}
            </div>
        </aside>

        <aside class="sidebar right" id="sidebar-right">
            <div class="sidebar-header">
                <span class="sidebar-title">Personalizza</span>
                <button class="nav-btn" onclick="UI.closeSidebars()">✕</button>
            </div>
            <div class="sidebar-content">
                ${menuRightContent}
            </div>
        </aside>

        <div class="backdrop" id="backdrop"></div>

        <!-- TEMPLATES FOR DYNAMIC INJECTION -->
        <template id="tpl-menu-left">
            <div class="dyn-menu-header">
                <span class="dyn-menu-title">Navigazione</span>
                <button class="dyn-close-btn" onclick="UI.closeDynamicMenu()">✕</button>
            </div>
            ${menuLeftContent}
        </template>

        <template id="tpl-menu-right">
            <div class="dyn-menu-header">
                <span class="dyn-menu-title">Impostazioni</span>
                <button class="dyn-close-btn" onclick="UI.closeDynamicMenu()">✕</button>
            </div>
            ${menuRightContent}
        </template>
        `;
        window.UI?.syncToggles?.();
        window.CronoBlur?.syncUI?.();
    }
}

customElements.define('crono-navbar', GlobalNavbar);

/* =========================================================
   CronoBlur™ — caricamento automatico su tutte le pagine.
   navbar.js è già incluso ovunque, quindi basta questo
   loader: nessun altro file HTML da modificare.
   Per escluderlo da una pagina: <html data-no-blur>
   ========================================================= */
(function loadCronoBlur() {
    if (window.CronoBlur || document.documentElement.hasAttribute('data-no-blur')) return;
    if (document.querySelector('script[data-cronoblur]')) return;
    let src = '/js/cronoblur.js';
    try {
        const me = document.currentScript;
        if (me && me.src) src = new URL('../js/cronoblur.js?v=5', me.src).href;
    } catch (e) {}
    const s = document.createElement('script');
    s.src = src;
    s.async = true;
    s.setAttribute('data-cronoblur', '');
    document.head.appendChild(s);
})();

/* =========================================================
   Modalità minimale "iOS 18" — caricamento automatico.
   Stessa logica di CronoBlur: navbar.js è ovunque, quindi
   CSS e JS arrivano su tutte le pagine senza toccare gli HTML.
   Si attivano solo con body.old-design-mode.
   ========================================================= */
(function loadIOSMinimal() {
    if (window.CronoIOS || document.querySelector('[data-ios-minimal]')) return;
    let base = '/';
    try {
        const me = document.currentScript;
        if (me && me.src) base = new URL('../', me.src).href;
    } catch (e) {}
    const css = document.createElement('link');
    css.rel = 'stylesheet';
    css.href = base + 'css/ios-minimal.css?v=8';
    css.setAttribute('data-ios-minimal', '');
    document.head.appendChild(css);
    const js = document.createElement('script');
    js.src = base + 'js/ios-minimal.js?v=5';
    js.defer = true;
    js.setAttribute('data-ios-minimal', '');
    document.head.appendChild(js);
})();

/* Lingua: traduzione di tutte le pagine (js/lang.js). */
(function loadLang() {
    if (window.CronoLang || document.querySelector('[data-crono-langjs]')) return;
    const me = document.currentScript;
    const s = document.createElement('script');
    s.src = me && me.src ? new URL('../js/lang.js', me.src).href : '/js/lang.js';
    s.setAttribute('data-crono-langjs', '');
    document.head.appendChild(s);
})();

/* CronoGlass: js/glass.js + css/glass.css */
(function loadGlass() {
    if (window.CronoGlass || document.querySelector('[data-crono-glass]')) return;
    const me = document.currentScript;
    const url = (path) => me && me.src ? new URL('../' + path, me.src).href : '/' + path;
    const css = document.createElement('link');
    css.rel = 'stylesheet'; css.href = url('css/glass.css?v=8'); css.setAttribute('data-crono-glass', '');
    const js = document.createElement('script');
    js.src = url('js/glass.js?v=6'); js.setAttribute('data-crono-glass', '');
    document.head.append(css, js);
})();

/* Accessibilità: css/a11y.css, sempre dopo gli altri fogli. */
(function loadA11y() {
    if (document.querySelector('[data-crono-a11y]')) return;
    const me = document.currentScript;
    const css = document.createElement('link');
    css.rel = 'stylesheet';
    css.href = me && me.src ? new URL('../css/a11y.css', me.src).href : '/css/a11y.css';
    css.setAttribute('data-crono-a11y', '');
    document.head.appendChild(css);
})();

/* Strumenti più usati: conta le aperture, solo in questo browser (per la home). */
(function countToolUsage() {
    const tools = ['converti', 'ridimensiona', 'crop-immagini', 'ruota-immagini', 'flip-immagini', 'filtri', 'colora', 'taglia-video', 'qr'];
    const id = location.pathname.split('/').filter(part => part && part !== 'index.html').pop();
    if (window.self !== window.top || !tools.includes(id)) return;
    try {
        const usage = JSON.parse(localStorage.getItem('crono-usage') || '{}');
        usage[id] = { n: ((usage[id] && usage[id].n) || 0) + 1, t: Date.now() };
        localStorage.setItem('crono-usage', JSON.stringify(usage));
    } catch (e) {}
})();

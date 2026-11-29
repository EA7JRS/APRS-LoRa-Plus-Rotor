/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ Rotor. GPL-3.0-or-later (ver LICENSE).
 */

#pragma once
// WebUI: una sola pagina. Habla con el mismo protocolo JSON que la app (POST /api, una orden por linea)

static const char WEB_PAGE[] = R"HTML(<!DOCTYPE html>
<html lang="es"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>APRS LoRa+ Rotor</title>
<style>
.sm{display:flex;align-items:center;gap:8px;margin:6px 0}.smc{flex:1}.smb,.sml{display:flex}.smb{align-items:flex-end}.smg{display:flex;gap:2px;align-items:flex-end}.smg i{flex:1;height:10px;border-radius:2px}.smg.p i{height:13px}.smt{width:2px;height:16px;margin:0 3px;border-radius:1px;background:var(--fg);opacity:.8}.sml{font:500 10px/1.2 "Barlow Condensed","Roboto Condensed","Arial Narrow",sans-serif;color:#6F8293;padding-top:1px}.sml span{text-align:left}.sml .r span{text-align:right}.smv{font:18px "Share Tech Mono",ui-monospace,monospace;color:#4A5D70}
/* Aspecto claro / oscuro / automatico (el del sistema), como las demas WebUI de EA7JRS; se guarda en el navegador */
:root{--bg:#f6f7f9;--card:#ffffff;--fg:#1b1f24;--mut:#5b6670;--acc:#0b6bcb;--red:#cf222e;--ok:#1a7f37;--btn:#eef1f4;--bd:#d8dde3;--inp:#ffffff}
:root[data-tema="oscuro"]{--bg:#10151c;--card:#19212b;--fg:#e6edf3;--mut:#8b98a5;--acc:#4aa3ff;--red:#ff5d5d;--ok:#3fb950;--btn:#263241;--bd:#33475c;--inp:#0d1218}
@media(prefers-color-scheme:dark){:root:not([data-tema="claro"]){--bg:#10151c;--card:#19212b;--fg:#e6edf3;--mut:#8b98a5;--acc:#4aa3ff;--red:#ff5d5d;--ok:#3fb950;--btn:#263241;--bd:#33475c;--inp:#0d1218}}
*{box-sizing:border-box}body{margin:0;font-family:system-ui,sans-serif;background:var(--bg);color:var(--fg)}
/* Cabecera como la del tracker APRS LoRa+: logo, "APRS LoRa+" y debajo "Rotor" con la version */
header{background:#131a22;border-bottom:2px solid transparent;border-image:linear-gradient(90deg,#3ce68a,#28b5e1) 1;height:56px;display:flex;align-items:center;gap:10px;padding:0 16px;position:sticky;top:0;z-index:10}
header .logo{height:40px;width:40px;flex-shrink:0;border-radius:8px}
header .brand{font-weight:600;color:#fff;font-size:1.1rem;display:flex;flex-direction:column;line-height:1.1}
header .brand-sub{font-weight:400;font-size:.68rem;opacity:.95;letter-spacing:.02em;color:#28b5e1}
header .right{margin-left:auto;display:flex;align-items:center;gap:10px;color:#fff;font-size:12px;text-align:right}
header .right #hdr{opacity:.85}
.thm{position:relative}
.thm>button{background:transparent;border:1px solid rgba(255,255,255,.3);color:#fff;border-radius:8px;padding:6px 10px;font-size:13px;cursor:pointer}
.thm .menu{display:none;position:absolute;right:0;top:calc(100% + 6px);min-width:12rem;background:var(--card);border:1px solid var(--bd);border-radius:10px;padding:4px;box-shadow:0 10px 30px rgba(0,0,0,.35);z-index:20}
.thm .menu.open{display:block}
.thm .menu button{display:block;width:100%;text-align:left;background:transparent;border:0;border-radius:7px;color:var(--fg);padding:8px 10px;font-size:14px;cursor:pointer}
.thm .menu button:hover{background:var(--btn)}
.thm .menu button.on{box-shadow:inset 3px 0 0 var(--acc)}
.thm .menu small{color:var(--mut);margin-left:6px}
main{max-width:980px;margin:auto;padding:12px;display:grid;gap:12px;grid-template-columns:repeat(auto-fit,minmax(300px,1fr))}
.c{background:var(--card);border-radius:10px;padding:14px}h3{margin:0 0 10px;font-size:15px;color:var(--mut);font-weight:600}
.big{font-size:34px;font-variant-numeric:tabular-nums}.row{display:flex;gap:8px;flex-wrap:wrap;align-items:center;margin:6px 0}
button{background:var(--btn);color:var(--fg);border:1px solid var(--bd);border-radius:8px;padding:10px 14px;font-size:15px;cursor:pointer}
button:active{background:var(--acc);color:#fff}button.stop{background:var(--red);border-color:var(--red);color:#fff;font-weight:700;flex:1}
input,select,textarea{background:var(--inp);color:var(--fg);border:1px solid var(--bd);border-radius:6px;padding:8px;font-size:15px}
input{width:90px}textarea{width:100%;height:320px;font-family:monospace;font-size:12px}
canvas{display:block;margin:auto;max-width:100%}.mut{color:var(--mut);font-size:13px}.f{font-weight:700}
.okc{color:var(--ok)}.bad{color:var(--red)}
a{color:var(--acc)}.btn-donate{display:inline-flex;align-items:center;gap:8px;background:#0070e0;color:#fff!important;border-radius:999px;padding:8px 18px;font-weight:600;text-decoration:none;font-size:14px}.btn-donate:hover{background:#003087;color:#fff}#about p{margin:6px 0;font-size:13px}
</style><script>
/* Aspecto: se aplica antes de pintar para que no haya parpadeo. Automático = día / noche por el orto y el ocaso
   en la posición de la estación (como sat-aprs); sin posición todavía, claro de 7 a 19 h local. */
(function(){var M=['sistema','claro','oscuro'];var P=null;
function md(){var m=null;try{m=localStorage.getItem('rotor-tema')}catch(e){}return M.indexOf(m)>=0?m:'sistema'}
function sunUp(lat,lon,now){var r=Math.PI/180,y=now.getUTCFullYear(),n=(Date.UTC(y,now.getUTCMonth(),now.getUTCDate())-Date.UTC(y,0,0))/864e5,dec=23.44*Math.sin(r*(360/365)*(n+284)),h=now.getUTCHours()+now.getUTCMinutes()/60,H=15*((h+lon/15)-12);return Math.asin(Math.sin(r*lat)*Math.sin(r*dec)+Math.cos(r*lat)*Math.cos(r*dec)*Math.cos(r*H))/r>-0.833}
function autoTheme(){if(P)return sunUp(P[0],P[1],new Date())?'claro':'oscuro';var h=new Date().getHours();return (h>=7&&h<19)?'claro':'oscuro'}
function ef(m){m=m||md();return m==='sistema'?autoTheme():m}
function ap(){var t=ef();document.documentElement.setAttribute('data-tema',t);return t}
window.TEMA={M:M,modo:md,poner:function(m){try{localStorage.setItem('rotor-tema',m)}catch(e){}return ap()},aplicar:ap,pos:function(la,lo){if(la!=null&&lo!=null){P=[la,lo];if(md()==='sistema')ap()}}};
try{ap()}catch(e){}
setInterval(function(){if(md()==='sistema')ap()},60000);
})();
</script></head><body>
<header><img class="logo" src="data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAAGAAAABgCAMAAADVRocKAAAAwFBMVEVap5tHstYqZmdh2qc2pZlg1eGK37cjbJJHkXc6nnWg6tAcJS4ZKU8gLTc92KYiQz5JfG4/sNgcJS4dMzocJS4dN0YcRUMgOUMiR0gkV1EmZVkbR2pr6akviLFS6KNy9LQcVk432JUcVXgrdJMkaIoxeGY2hmxL5JwgND2U+MQcZVZWp4lK25qG9rseZIgcJS42lbtP2ahv2qis+NE1mcU6pMwcJS5Pt40XQj1NyJEcJS4cJS5HlnpoxpswyZBSyes+MFLPAAAAQHRSTlP//////////////17////////+/wH//////////////////////////////////83///////8x////bLr/////1JGC+AAABxVJREFUeNq9mol2okgUhovNJd2dmSmGpQirCmhQowSDJmre/63mrwLtdJ+Ogt3MPTkGSPw/7lK3gIL8+9FeXt+e6G/Z09vryw+S5MP262+KnyGvvwT8KfmfEGfAG/2j9vYT4IX+cXv5COhA/0QgnenXBAGgHdkJ8NYV4K0CfKGd2RcBeOoO8MQBHTrAXSBdOsBdIC+0U3shr90CXkmzGtV/aU0qlTw10jVMYXZt1V4T0hNppF9pC9Xt1jzvGQ0IpJF8pc2c+O8B7G/HCc2tOLq9iiBX9bnQ1nQI6d3dPdd21yPEMbc/BKot4KwPeQbx5+dZr+fW1lvMnp97NcO4iLgC4EGPyd1s4Squu5jNxPnPsIt97CoJR9wEOOnrDnmeuakbLGZ3PYVUpnCHFvzoLI95CC8QyKX4mLqdzRZ+6s5mPTKIH79bPEDUAE6DBXH0kxNtAVs9zoM08hc9kjiPDrdKnm+Fj3HWEwh3sL1AIJ/qG/o2C/xoHriZEwptOU5IlmVkn8SP/EjoZL2FP/eD0tTN9gDdPgTzyA8gz5wwjDNEflZbT8kSTgXCdaMoOLBPCeRz/VzBV/M4ZCx09gpKJ6iLFAUVAJLFHCEfQFByprcF2Gsf+iQMWcj2+SLwUz9AKXEDyecV1OPOsXDvwtE1awn4a+4fo2BvQj/JUZG8UFGmGa/S7JD3ZgFn5AkIZgJCOv+E8BlgB30/0W2TlQt3jmrMEfWqgPhnkuW9IIVTJQNBdqOjv7PbePDX/D4KhH6VaWUvKomF3ES9OsnB9aM0yOUQBL92oXmI7F0wNJjJeKb9XMiHTB7wMs32scMYYImC2ChubLJt7O5YyyRvHbQABycZ+SXkGYsRlUXAbbHIy4Tx2s14fl2Z/6fdPMnf+zRToO/uTZRKfIC4j1KqLAgOon6r/OJcDGPadhygUwyUY+Qm0Gd7V6QU5vIPP00Vt3TgROwjvyVmOKv1QIOxne8OTGY7O96SAveQDeI4TvZlHoj8xryC/HQuG5/qfwqY2pjo9e1guGW27IpMD+TQNHndmxjZuYg+vDOTkum2NW3Vi4Cw0FsM3uhRqS5veSWE2dlCp3TTKPVlMV2fAqS3bNdTS1yn7NLjHJk2GSFiH/UTxw7ym0bR3BGXMVZbQE0whF6J+CemGWuapIsDIXl+zh5DPrp2js3Pv45Qa4BlW8w2zHie4ONO00gNOCwW5NExY3/ATBs/JwduAOhEYwYU+IZUecDYIwAHdCWMZsRNMS7pX5z0p5Zha9r7mEdeV88A5/HAxxnvF/b4/V1zDMu47apiatFY20ga4R6MNekdADPLlRyTTuAqShkS7X2j7Q2M40+vvC6HiBJts5EkBIGO3zcCsFPqboEMm9q7JGkl/twWMNWBmBoWLbViIxFdAAps1ID1Gh9pqRMOUEzhgN7+0hHfU6SikMaUA6QVJ9lOMhzOo2g3TBJHh1sbKa8idMOlo2FY602x+gDABhpFqB6PwxB9Q5ffN8XGZbd6wGd+dbWSJhXA+2eFDV6nqqoOUUI2AEWhrm8HwAPV8yoPJhtv42EDBLO8Xw9F7cKt1Wpt3wQQMdI5QOjSSdEvBAAEB/HnDYKqkuepAFg3AlBFAKwka8oB4xUAUxjOGJXJD642AOyMmz2waKL0ESOZWlT2Jp7HK174YPPf1JJWnqdk1LoRMLV0tvaqGAGwXHrFaoUfbt5qrPO8eP11TK1bbqHqgbBT4cLGpgCM+svJZMxtMllOCri18fp9b32pUVzxQMRo3B97HvbH/eXJ+iOuT70CLJLpIkJW65vAKSYRCyPBg0oxptQA57tNKALEvVk73FG0lttuY1GJ90uEpIDgN+uDIWab8WS8VEs4cFuI6ixgMCP0y8Kz6Lfpt2/nv40LcCdjPowN/XYAXIjXiPoEFTQRYa4YsrfCwUlfGVLjogP02rMKfFtVRzjXEYbBWOaxsWwZm+KYOjev6F/zwEK7sNdQ6/dHo2W/znB/Mhr1cUTGGPhNQDWc70eQrwxj4bz9oA7rDN8IqG9nLf2oPozOqg/f9REg64oDDQA4SdsH4eFHGz3IvlPPxjcD6knBos79z/qwdUKvnv81gBjP6M00Of4sb5QqvX7+VwHchyn3QVWNH/XVnW5czXADQJ1oA4n+SDASkeAGjx6vAkRXhZYdJcaDUdmDIadMNNHp1UebjQCcoLMo/loDoO/QJvFpBDiXEovkivDVnsv00gVvW4DFnUApORH7Wuk3KtDGgNMNlVERvtq7hNYXi/qfAQBRDQgagyD0Gz+7bgioxgPyIEfx8aTf7IstAHACmT7GrfRbAYSsTps/2xeA5isseu1HC3X+eL/FIlrbxYlqgaLzJZbOF4k6X+bqfqGu86XG7hdLO1/u7X7Buvsl985fGuj+tYfuX9z4H1496f7lmY5e//kPJSDz296URR4AAAAASUVORK5CYII=" alt="APRS LoRa+" width="40" height="40"><span class="brand"><span class="brand-name">APRS LoRa+</span><small class="brand-sub">Rotor <span class="ver" id="ver"></span></small></span><div class="right"><span id="hdr"></span><div class="thm"><button id="themeBtn" type="button" aria-haspopup="true" aria-expanded="false" title="Aspecto">◐</button><div class="menu" id="themeMenu" role="menu"><button type="button" role="menuitemradio" data-t="sistema">Automático<small>día / noche</small></button><button type="button" role="menuitemradio" data-t="claro">Claro</button><button type="button" role="menuitemradio" data-t="oscuro">Oscuro</button></div></div><div class="thm"><button id="cfgBtn" type="button" aria-haspopup="true" aria-expanded="false" title="Configuración" aria-label="Configuración"><svg viewBox="0 0 24 24" width="18" height="18" fill="currentColor" aria-hidden="true" style="vertical-align:middle"><path d="M19.14 12.94c.04-.3.06-.61.06-.94 0-.32-.02-.64-.07-.94l2.03-1.58a.49.49 0 0 0 .12-.61l-1.92-3.32a.488.488 0 0 0-.59-.22l-2.39.96c-.5-.38-1.03-.7-1.62-.94l-.36-2.54a.484.484 0 0 0-.48-.41h-3.84c-.24 0-.43.17-.47.41l-.36 2.54c-.59.24-1.13.57-1.62.94l-2.39-.96c-.22-.08-.47 0-.59.22L2.74 8.87c-.12.21-.08.47.12.61l2.03 1.58c-.05.3-.09.63-.09.94s.02.64.07.94l-2.03 1.58a.49.49 0 0 0-.12.61l1.92 3.32c.12.22.37.29.59.22l2.39-.96c.5.38 1.03.7 1.62.94l.36 2.54c.05.24.24.41.48.41h3.84c.24 0 .44-.17.47-.41l.36-2.54c.59-.24 1.13-.56 1.62-.94l2.39.96c.22.08.47 0 .59-.22l1.92-3.32c.12-.22.07-.47-.12-.61l-2.01-1.58zM12 15.6c-1.98 0-3.6-1.62-3.6-3.6s1.62-3.6 3.6-3.6 3.6 1.62 3.6 3.6-1.62 3.6-3.6 3.6z"/></svg></button><div class="menu" id="cfgMenu" role="menu"><button type="button" data-adv="catEstacion">Estación</button><button type="button" data-adv="catConn">Conectividad</button><button type="button" data-adv="catRotor">Rotor</button><button type="button" data-adv="catAntena">Antena</button><button type="button" data-adv="calCard">Calibración</button><button type="button" data-adv="catGps">GPS</button><div style="border-top:1px solid var(--bd);margin:4px 0"></div><button type="button" data-adv="cfgCard">Configuración avanzada</button><button type="button" data-adv="about">Acerca de</button></div></div></div></header>
<script>
// S-meter como el de la app Android (Widgets.kt SMeterBar): colores IARU, apagados al 15 %
const SMC=['#4FC3E0','#52D4C0','#5BDFA0','#72E688','#96EA74','#D4E650','#F2DE3E','#FFCF33','#FF9A2E','#FF5A3C','#FF4636','#FF3A33','#FF3030','#FF2A2A','#FF2424'];
function smSet(v){const A=document.getElementById('smA'),B=document.getElementById('smB');if(!A)return;
if(!A.children.length){for(let i=0;i<15;i++){const e=document.createElement('i');e.style.background=SMC[i];(i<9?A:B).appendChild(e);}}
const lit=v<0?0:Math.min(15,v),seg=[...A.children,...B.children];seg.forEach((e,i)=>e.style.opacity=i<lit?1:.15);
const t=document.getElementById('csm');t.textContent=v<0?'S—':(v<=9?'S'+v:'S9+'+(lit-9)*10);t.style.color=lit?SMC[lit-1]:'#4A5D70';}
(function(){var l=document.createElement("link");l.rel="icon";l.href=document.querySelector("header .logo").src;document.head.appendChild(l)})()</script>
<main>
<div class="c"><h3>Posición</h3>
<canvas id="cmp" width="260" height="260"></canvas>
<div class="row" style="justify-content:space-around"><div style="text-align:center"><div class="mut">Az</div><div class="big" style="position:relative;display:inline-block"><span id="az">--</span><span style="position:absolute;left:100%;top:.16em;font-size:.4em;line-height:1;color:var(--mut)">°</span></div></div><div style="text-align:center" id="elbox"><div class="mut">El</div><div class="big" style="position:relative;display:inline-block"><span id="el">--</span><span style="position:absolute;left:100%;top:.16em;font-size:.4em;line-height:1;color:var(--mut)">°</span></div></div></div>
<div class="row mut" style="justify-content:space-around"><span id="tgt"></span><span id="st"></span></div>
<div class="row mut" id="aprs"></div>
<div class="row mut" id="hdgInfo" style="display:none"></div>
<div class="row mut" id="attInfo" style="display:none"></div></div>

<div class="c"><h3>Mando</h3>
<div class="row"><input id="gaz" type="number" step="0.1" placeholder="AZ"><input id="gel" type="number" step="0.1" placeholder="EL"><button onclick="go()">Ir</button></div>
<div class="row"><button data-m="ccw">⟲ CCW</button><button data-m="cw">CW ⟳</button><button data-m="up">▲ UP</button><button data-m="down">▼ DOWN</button></div>
<div class="row"><button class="stop" onclick="cmd({c:'stop'})">STOP</button></div>
<div class="row"><button onclick="cmd({c:'park'})">Park</button><button onclick="cmd({c:'clear'})">Borrar fallo</button></div>
<div class="row"><button onclick="cmd({c:'track',t:'sun'})">☀ Sol</button><button onclick="cmd({c:'track',t:'moon'})">☾ Luna</button><button id="satBtn" onclick="satPick()">🛰 SAT</button><button onclick="h1Toggle()">📡 H1</button><button onclick="cmd({c:'track',t:'off'})">Dejar de seguir</button></div>
<div id="h1p" style="display:none;border:1px solid var(--bd);border-radius:8px;padding:8px;margin-top:6px">
<div class="row"><label class="mut">Fuente <select id="h1pre" onchange="h1Pre()"><option value="">— elige o escribe —</option><option value="g0,0">Centro galáctico (l0 b0)</option><option value="g90,0">Cygnus, plano galáctico (l90 b0)</option><option value="g140,0">Perseo, plano (l140 b0)</option><option value="g180,0">Anticentro (l180 b0)</option><option value="r350.85,58.815">Casiopea A</option><option value="r299.868,40.734">Cygnus A</option></select></label></div>
<div class="row"><label class="mut">RA ° <input id="h1ra" type="number" step="0.01" style="width:90px"></label><label class="mut">Dec ° <input id="h1dec" type="number" step="0.01" style="width:90px"></label></div>
<div class="row"><label class="mut">gal l ° <input id="h1l" type="number" step="0.1" style="width:80px"></label><label class="mut">gal b ° <input id="h1b" type="number" step="0.1" style="width:80px"></label></div>
<div class="row"><button onclick="h1Track()">Seguir (sidéreo)</button><button onclick="cmd({c:'track',t:'off'})">Dejar</button></div>
<div class="row"><button onclick="drRun(true)">Barrido por deriva</button><button onclick="drRun(false)">Parar</button><span class="mut" id="drOut" style="margin-left:6px"></span></div>
<p class="mut">Apunta y sigue un punto fijo del cielo con el giro sidéreo de la Tierra (línea de hidrógeno 1420 MHz, solo recepción). Escribe RA/Dec (J2000) o coordenadas galácticas l/b, o elige una fuente. El <b>barrido por deriva</b> recorre declinaciones en el meridiano (ajustes <code>drift</code>): en cada una se queda fija mientras el cielo cruza el haz y registra el apuntado en un CSV.</p></div>
<p class="mut">Mantén pulsado CW / CCW / UP / DOWN para mover a mano.</p></div>

<div id="rightcol" style="display:flex;flex-direction:column;gap:12px">
<div class="c" id="gpsc" style="display:none">
<div style="display:flex;align-items:center;justify-content:space-between;margin-bottom:8px"><h3 style="margin:0">GPS</h3><span id="gstat" class="mut"></span></div>
<div id="gpos" style="font-size:22px;font-variant-numeric:tabular-nums">—</div>
<div class="mut" id="gmeta" style="margin-top:4px"></div></div>

<div class="c" id="trkc" style="display:none">
<div style="display:flex;align-items:center;justify-content:space-between;margin-bottom:6px"><h3 style="margin:0">Objetivo</h3><span id="trkName" style="font-size:18px">—</span></div>
<div class="row" style="justify-content:space-around;margin:4px 0"><div style="text-align:center"><div class="mut">Az</div><div style="position:relative;display:inline-block;font-size:24px;color:var(--fg);font-variant-numeric:tabular-nums"><span id="trkAz">--</span><span style="position:absolute;left:100%;top:.14em;font-size:.4em;line-height:1;color:var(--mut)">°</span></div></div><div style="text-align:center"><div class="mut">El</div><div style="position:relative;display:inline-block;font-size:24px;color:var(--fg);font-variant-numeric:tabular-nums"><span id="trkEl">--</span><span style="position:absolute;left:100%;top:.14em;font-size:.4em;line-height:1;color:var(--mut)">°</span></div></div></div>
<div class="mut" id="trkInfo" style="font-size:13px"></div></div>
</div>

<div class="c" id="catc" style="display:none"><h3>CAT · emisora <span class="mut" id="crig"></span></h3>
<div class="row"><span class="big" id="cf">---.---.---</span><span class="mut">MHz</span><span id="cm"></span><span id="cp"></span><span id="cl"></span></div>
<div class="sm"><div class="smc"><div class="smb"><div class="smg" id="smA" style="flex:9"></div><div class="smt"></div><div class="smg p" id="smB" style="flex:6"></div></div>
<div class="sml"><div style="flex:9;display:flex"><span style="flex:2">1</span><span style="flex:2">3</span><span style="flex:2">5</span><span style="flex:2">7</span><span style="flex:1;color:#FF9A2E">9</span></div><div style="width:8px"></div><div class="r" style="flex:6;display:flex"><span style="flex:1">+20</span><span style="flex:1">+40</span><span style="flex:1">+60</span></div></div></div>
<span class="smv" id="csm">S—</span></div>
<div class="row mut"><span id="ctx"></span><span id="ctn"></span><span id="ctr"></span></div>
<div class="row"><input id="cfi" type="number" step="0.000001" placeholder="MHz"><button onclick="catF()">Sintonizar</button></div>
<div class="row"><input id="ctone" type="number" step="0.1" min="0" max="254.1" placeholder="CTCSS Hz (0 = no)"><button onclick="cmd({c:'catset',tone:+$('ctone').value||0})">Tono</button></div>
<div class="row"><button onclick="catT(-1)">−</button><select id="cst"><option value="10">10 Hz</option><option value="100">100 Hz</option><option value="1000" selected>1 kHz</option><option value="5000">5 kHz</option><option value="12500">12,5 kHz</option><option value="25000">25 kHz</option><option value="100000">100 kHz</option></select><button onclick="catT(1)">+</button></div>
<div class="row" id="cmodes"></div>
<div class="row"><button id="cvfo" onclick="cmd({c:'catset',vfo:'swap'})">A / B</button><button id="csplit" onclick="cmd({c:'catset',split:!(cat&&cat.sp)})">Split</button><button id="ctrk" onclick="catTrk()">Seguir satélite</button><button id="cptt" class="stop">PTT</button></div>
<div class="row" id="cbands"></div>
<div class="row" id="cbwr" style="display:none"><span class="mut">Filtro</span><select id="cbw" onchange="cmd({c:'catset',bw:+this.value})"></select></div>
<h3 style="margin-top:10px">Memorias</h3>
<div id="cmem" class="mut">—</div>
<div class="row"><input id="cmn" maxlength="16" placeholder="Nombre"><button onclick="memOp({op:'save',n:$('cmn').value})">Guardar lo actual</button></div>
<h3 style="margin-top:10px">Antena</h3>
<div class="row"><canvas id="swc" width="260" height="260" style="max-width:260px;background:#0d1219;border-radius:10px"></canvas>
<div style="flex:1;min-width:180px"><div class="mut" id="swst">Barrido: el S-meter en cada punto del giro</div>
<div class="row"><input id="swf" type="number" value="0" style="width:64px" title="desde °"><input id="swt" type="number" value="355" style="width:64px" title="hasta °"><input id="sws" type="number" value="5" style="width:52px" title="paso °"></div>
<div class="row"><button onclick="swRun(1)">Barrido</button><button onclick="cmd({c:'peak',on:true,span:10,step:2})">Auto-pico ±10°</button><button class="stop" onclick="swRun(0)">Parar</button></div>
<div class="row"><button id="swgo" onclick="swGo()" disabled>Apuntar al máximo</button><a id="swcsv" class="mut" href="/sd" style="display:none">CSV en la microSD</a></div>
<div class="mut" id="ibpst"></div>
<div class="row"><button onclick="cmd({c:'track',t:'ibp'})">IBP corto</button><button onclick="cmd({c:'track',t:'ibp',lp:true})">IBP largo</button><button onclick="cmd({c:'track',t:'off'})">IBP parar</button></div></div></div>
<p class="mut">El PTT solo emite mientras se mantiene pulsado y si está permitido en la configuración (<code>cat.ptt</code>). El seguimiento con Doppler lo alimenta la app o el tracker (<code>cattrack</code>); GPredict puede usar directamente rigctld. Cada banda recuerda su última frecuencia y modo. El barrido gira la antena y lee el S-meter en cada punto (diagrama polar; con microSD, CSV); el auto-pico afina ±10° alrededor de donde apunta. IBP: con la emisora en 14.100, 18.110, 21.150, 24.930 o 28.200, el rotor apunta a la baliza del NCDXF que está emitiendo.</p></div>


</main>
<div id="advOvl" onclick="if(event.target===this)advClose()" style="display:none;position:fixed;inset:0;background:rgba(0,0,0,.55);z-index:50;align-items:flex-start;justify-content:center;padding:20px 12px;overflow:auto"><div style="width:100%;max-width:820px"><div style="display:flex;justify-content:flex-end;margin-bottom:8px"><button onclick="advClose()" style="padding:6px 12px">× Cerrar</button></div>
<div class="c adv" style="display:none" id="catAntena"><h3>Antena</h3>
<div class="row"><select id="selAnt" style="min-width:220px" onchange="antApply(this.value)"></select></div>
<p class="mut">Perfil mecánico de la antena (ejes, reducciones, topes): FB250+ o cualquier otro archivo. Solo con motores paso a paso en la Raspberry. Cambiar reinicia el equipo.</p>
<div class="row mut" id="hatInfo" style="display:none;border-top:1px solid var(--bd);padding-top:8px"></div>
<div style="border-top:1px solid var(--bd);margin:10px 0 6px"></div><b class="mut">Calibrar ganancia (dos puntos)</b>
<div class="row"><select id="calAx"><option value="az">Acimut</option><option value="el">Elevación</option><option value="x">Inclinación</option></select><button onclick="calMark()">Marcar punto A</button><input id="calDeg" type="number" step="0.1" placeholder="grados A→B" style="width:120px"><button onclick="calGain(false)">Calcular</button></div>
<div class="row mut" id="calOut"></div>
<p class="mut">Lleva el eje a una referencia y pulsa «Marcar punto A». Muévelo a mano (flechas) a otra referencia conocida, escribe los grados reales que ha girado y pulsa «Calcular»: propone la reducción <code>gear</code> real. «Aplicar» la guarda en el perfil y reinicia.</p>
<div style="border-top:1px solid var(--bd);margin:10px 0 6px"></div><b class="mut">Calibrar con Inmarsat</b>
<div class="row"><label class="mut">Longitud sat. <input id="inmLon" type="number" step="0.1" style="width:90px"></label><button onclick="inmPoint(false)">Apuntar</button><button onclick="inmPoint(true)">Fijar aquí</button></div>
<div class="row mut" id="inmOut"></div>
<p class="mut">Apunta al satélite Inmarsat geoestacionario con la posición del GPS. Afina a mano hasta el máximo de señal de su baliza y pulsa «Fijar aquí»: el cero de acimut y elevación se corrige a los grados calculados. Longitud del satélite en grados (E +, O −); 25 = I-4 F2 (EMEA). Necesita posición GPS.</p>
<div style="border-top:1px solid var(--bd);margin:10px 0 6px"></div><div class="row"><button onclick="sgRead()">Leer StallGuard (TMC2209)</button><span class="mut" id="sgOut" style="margin-left:8px"></span></div>
<p class="mut">Lectura de StallGuard de los ejes con driver TMC2209, para afinar el umbral <code>sgthrs</code> del homing sensorless (busca el final de carrera por el bloqueo del motor, sin interruptor). Ver RASPBERRY_HATS.md.</p>
<div style="border-top:1px solid var(--bd);margin:10px 0 6px"></div><b class="mut">Modelo de apuntado</b>
<div class="row"><select id="ptRef"><option value="sun">Sol</option><option value="moon">Luna</option><option value="inmarsat">Inmarsat</option></select><button onclick="ptAdd()">Añadir referencia</button><button onclick="ptFit()">Ajustar</button></div>
<div class="row"><label class="mut"><input type="checkbox" id="ptOn" onchange="ptEnable(this.checked)" style="width:auto"> Aplicar el modelo</label><button onclick="ptClear()">Borrar referencias</button><button onclick="pkRun(true)">Auto-pico (SDR)</button><button onclick="pkRun(false)">Parar</button></div>
<div class="row mut" id="ptOut"></div>
<p class="mut">Apunta a una referencia conocida (Sol, Luna, Inmarsat), afina a mano hasta centrarla y pulsa «Añadir referencia»; repite con 3 o más y pulsa «Ajustar» para corregir el desalineado mecánico del montaje. Con una sonda de potencia del SDR configurada (<code>peak</code>), «Auto-pico» afina solo barriendo una rejilla.</p></div>

<div class="c adv" style="display:none" id="catRotor"><h3>Rotor</h3>
<div id="rotPi" style="display:none">
<label class="mut" style="display:block;margin:6px 0">Rotor / antena (Hamlib)<select id="selHl" style="display:block;width:260px;margin-top:4px" onchange="hlSel(this.value)">
<option value="1">Dummy (pruebas)</option><option value="seatel">Antena Sea Tel (rotctld local 4543)</option><option value="2">rotctld en red (NET rotctl)</option>
<option value="601">Yaesu GS-232A</option><option value="603">Yaesu GS-232B</option><option value="602">Yaesu / Kenpro GS-232</option>
<option value="202">EasyComm II</option><option value="204">EasyComm III</option><option value="201">EasyComm I</option>
<option value="901">SPID Rot2Prog</option><option value="902">SPID Rot1Prog</option><option value="405">Green Heron RT-21</option>
<option value="403">Hy-Gain DCU-1</option><option value="401">Idiom Press Rotor-EZ</option><option value="">Otro (número)…</option></select></label>
<div class="row"><label class="mut">Modelo nº <input id="hlModel" type="number" style="width:90px"></label><label class="mut">Puerto <input id="hlDev" style="width:140px"></label><label class="mut">Baudios <input id="hlSpeed" type="number" style="width:80px"></label></div></div>
<div id="rotEsp" style="display:none">
<label class="mut" style="display:block;margin:6px 0">Control<select id="selDrv" style="display:block;width:260px;margin-top:4px" onchange="rotDrv()">
<option value="0">Control directo (relés / puente H)</option><option value="1">Pasarela serie a un controlador</option><option value="2">rotctld de otra caja (red)</option></select></label>
<div id="rotProto" class="row"><label class="mut">Controlador <select id="selProto" style="width:180px"><option value="0">Yaesu GS-232A</option><option value="1">Yaesu GS-232B</option><option value="2">EasyComm II</option><option value="3">SPID Rot2Prog</option><option value="4">Bus RS485 propio</option></select></label></div>
<div id="rotRemote" class="row"><label class="mut">IP <input id="rmHost" style="width:140px"></label><label class="mut">Puerto <input id="rmPort" type="number" style="width:80px"></label></div></div>
<div class="row"><button onclick="rotorSave()">Guardar y reiniciar</button></div>
<p class="mut">El rotor o controlador que mueve la antena. En la Raspberry, cualquier modelo de Hamlib (lista completa con <code>rotctl -l</code>; elige uno o teclea el número). <b>Antena Sea Tel</b>: elige esa opción (usa el servicio <code>seatel_rotctld</code> local en el puerto 4543; instálalo con <code>install.sh --seatel</code>). En las placas ESP32: control directo, pasarela serie a un controlador (GS-232, EasyComm, SPID) o el rotctld de otra caja por la red.</p></div>

<div class="c adv" style="display:none" id="catEstacion"><h3>Estación</h3>
<div class="row"><label class="mut">Indicativo <input id="stCall" maxlength="9" style="width:120px;text-transform:uppercase"></label></div>
<div class="row"><label class="mut">Latitud <input id="stLat" type="number" step="0.00001"></label><label class="mut">Longitud <input id="stLon" type="number" step="0.00001"></label></div>
<div class="row"><button onclick="estSave()">Guardar y reiniciar</button></div>
<p class="mut">Indicativo APRS y coordenadas fijas de la estación (para sol / luna / satélites y la baliza) cuando no hay GPS. Con GPS propio, manda el GPS. El Bluetooth, la WiFi y los puertos de red están en <b>Conectividad</b>.</p></div>
<div class="c adv" style="display:none" id="catConn"><h3>Conectividad</h3>
<div id="cnWifiFw" style="display:none">
<div class="row"><label class="mut">WiFi modo <select id="cnMode"><option value="0">Punto de acceso</option><option value="1">Cliente</option><option value="2">Cliente + AP de reserva</option></select></label></div>
<div class="row"><label class="mut">SSID <input id="cnSsid" maxlength="32"></label><label class="mut">Contraseña <input id="cnPass" type="password" placeholder="(sin cambios)"></label></div>
<div class="row"><label class="mut">Contraseña del AP <input id="cnApPass" type="password" placeholder="(sin cambios)"></label><label class="mut">NTP <input id="cnNtp" maxlength="48"></label></div>
</div>
<p id="cnWifiPi" class="mut" style="display:none">La WiFi la gestiona el sistema operativo de la Raspberry Pi (<code>raspi-config</code> / NetworkManager). La hora va por NTPsec (<code>ntp.roa.es</code>).</p>
<div class="row"><b>Bluetooth</b></div>
<div id="cnBtPi" style="display:none">
<div class="row"><label class="mut"><input type="checkbox" id="cnBle"> BLE para la app</label><label class="mut"><input type="checkbox" id="cnSpp"> SPP GS-232 (tracker)</label></div>
<p class="mut">Apaga el BLE si en este equipo el Bluetooth lo usa otro programa (p. ej. Meshtastic): la app se conecta entonces por WiFi (TCP 4534) con la IP o el nombre <code>.local</code>.</p>
</div>
<div id="cnBtFw" style="display:none">
<div class="row"><label class="mut">Bluetooth <select id="cnBtMode"><option value="0">Apagado</option><option value="1">BLE (app)</option><option value="2">BLE + SPP (GS-232)</option></select></label></div>
</div>
<div class="row"><b>Red</b></div>
<div class="row"><label class="mut"><input type="checkbox" id="cnRot"> rotctld (Hamlib)</label><label class="mut">Puerto <input id="cnRotPort" type="number" style="width:90px"></label></div>
<div class="row"><label class="mut">JSON (app) puerto <input id="cnApiPort" type="number" style="width:90px"></label><label class="mut" id="cnWebRow">WebUI puerto <input id="cnWebPort" type="number" style="width:90px"></label></div>
<div class="row"><button onclick="connSave()">Guardar y reiniciar</button></div>
<p class="mut">rotctld (Hamlib NET rotctl, modelo 2), el protocolo JSON de la app por TCP y la WebUI. Cambiar el puerto de la WebUI te obliga a volver a entrar por el nuevo.</p></div>

<div class="c adv" style="display:none" id="catGps"><h3>GPS</h3>
<div id="gpsPi" style="display:none">
<div class="row"><label class="mut"><input type="checkbox" id="gpOn" style="width:auto"> GPS propio (gpsd)</label></div>
<div class="row"><label class="mut">Host <input id="gpHost" style="width:130px"></label><label class="mut">Puerto <input id="gpPort" type="number"></label></div>
<div class="row"><label class="mut"><input type="checkbox" id="gpHold" style="width:auto"> Congelar posición parado (evita el baile del fix)</label></div>
<div class="row"><label class="mut">Arranque m/s <input id="gpHS" type="number" step="0.01" style="width:70px"></label><label class="mut">Parada m/s <input id="gpHP" type="number" step="0.01" style="width:70px"></label><label class="mut">Salto m <input id="gpHM" type="number" step="1" style="width:60px"></label></div>
<div class="row"><label class="mut">Static hold en el receptor u-blox <select id="gpUbx" style="width:170px"><option value="">no tocar</option><option value="m8">u-blox 8 (Uputronics)</option><option value="m10">u-blox M10 (MAX-M10S)</option><option value="x20">u-blox ZED-X20P</option></select></label></div>
<div class="row"><label class="mut">Veloc. cm/s <input id="gpSC" type="number" style="width:70px"></label><label class="mut">Dist. m <input id="gpSD" type="number" style="width:60px"></label></div>
<p class="mut">Cliente gpsd (Uputronics GPS/RTC HAT). Host 127.0.0.1 para el gpsd local; su posición manda sobre la fija de Estación. Con <i>Congelar posición parado</i> el baile del fix (unos metros) no mueve el apuntado; al moverse de verdad (coche / barco) sigue el fix en vivo. El <i>static hold</i> hace lo mismo dentro del receptor M10.</p></div>
<div id="gpsEsp" style="display:none">
<div class="row"><label class="mut"><input type="checkbox" id="gpEOn" style="width:auto"> Receptor u-blox en un conector (NMEA por UART)</label></div>
<div class="row"><label class="mut">UART <select id="gpEUart" style="width:70px"><option value="1">1</option><option value="2">2</option></select></label><label class="mut">RX GPIO <input id="gpERx" type="number" style="width:70px"></label><label class="mut">TX GPIO <input id="gpETx" type="number" style="width:70px"></label><label class="mut">Baudios <input id="gpEBaud" type="number" style="width:80px"></label></div>
<div class="row"><label class="mut"><input type="checkbox" id="gpEHold" style="width:auto"> Congelar posición parado (evita el baile del fix)</label></div>
<div class="row"><label class="mut">Arranque m/s <input id="gpEHS" type="number" step="0.01" style="width:70px"></label><label class="mut">Parada m/s <input id="gpEHP" type="number" step="0.01" style="width:70px"></label><label class="mut">Salto m <input id="gpEHM" type="number" step="1" style="width:60px"></label></div>
<div class="row"><label class="mut">Static hold en el receptor u-blox <select id="gpEUbx" style="width:170px"><option value="">no tocar</option><option value="m8">u-blox 8 (Uputronics)</option><option value="m10">u-blox M10 (MAX-M10S)</option><option value="x20">u-blox ZED-X20P</option></select></label></div>
<div class="row"><label class="mut">Veloc. cm/s <input id="gpESC" type="number" style="width:70px"></label><label class="mut">Dist. m <input id="gpESD" type="number" style="width:60px"></label></div>
<p class="mut">Módulo u-blox conectado al UART de un conector de la placa (TX solo hace falta para mandarle el <i>static hold</i>). El UART debe estar libre de la pasarela serie y del CAT. Su posición manda sobre la fija de Estación; <i>Congelar posición parado</i> y el <i>static hold</i> funcionan igual que con el GPS en red.</p></div>
<div class="row"><button onclick="gpsSave()">Guardar y reiniciar</button></div>
<div style="border-top:1px solid var(--bd);margin:10px 0"></div>
<label class="mut" style="display:block;margin:6px 0">Formato de coordenadas<select id="selCoord" style="display:block;width:220px;margin-top:4px"><option value="dec">Decimal</option><option value="dms">GMS</option><option value="ddm">GM (náutico)</option></select></label>
<label class="mut" style="display:block;margin:6px 0">Unidades<select id="selUnits" style="display:block;width:220px;margin-top:4px"><option value="metric">Métrico</option><option value="imperial">Imperial</option><option value="nautical">Náutico</option></select></label>
<p class="mut">Cómo se muestran las coordenadas (tarjeta GPS) y las unidades (altura y distancias). Se guardan en el navegador.</p></div>

<div class="c adv" style="display:none" id="calCard"><h3>Calibración (control directo)</h3>
<div class="row mut">Lectura en bruto: AZ <b id="raz">-</b> · EL <b id="rel">-</b> <span id="ru"></span></div>
<div class="row"><select id="cax"><option value="az">Acimut</option><option value="el">Elevación</option></select>
<input id="cdeg" type="number" step="0.1" placeholder="grados"></div>
<div class="row"><button onclick="cal('a')">Punto A aquí</button><button onclick="cal('b')">Punto B aquí</button><button onclick="here()">Corregir desfase</button></div>
<p class="mut">Lleva el rotor a un tope (p. ej. 0°) y pulsa «Punto A»; luego al otro (p. ej. 450°) y «Punto B». «Corregir desfase» hace que la posición actual valga los grados escritos.</p></div>

<div class="c adv" style="grid-column:1/-1;display:none" id="cfgCard"><h3>Configuración</h3>
<div class="row"><button onclick="loadCfg()">Leer</button><button onclick="saveCfg()">Guardar y reiniciar</button><a href="/update"><button>Actualizar firmware</button></a></div>
<textarea id="cfg" spellcheck="false"></textarea>
<p class="mut">Referencia de campos en docs/CONFIG.md del repositorio. Las contraseñas aparecen; no compartas esta página.</p>
<div class="row mut" id="info"></div><div class="row mut" id="sdrow" style="display:none"></div></div>
<div class="c adv" style="grid-column:1/-1;display:none" id="about"><h3>Acerca de</h3>
<p class="mut" id="buildInfo"></p>
<p id="updRow" style="display:none"><button onclick="doUpdate()">Actualizar software</button> <span class="mut" id="updMsg" style="margin-left:8px"></span></p>
<p>APRS LoRa+ Rotor &middot; &copy; 2026 Manuel - EA7JRS</p>
<p><b>APRS LoRa+</b> &mdash; EA7JRS: <a href="https://ea7jrs.github.io/APRS-LoRa-Plus/" target="_blank" rel="noopener">ea7jrs.github.io/APRS-LoRa-Plus</a> (instalador y proyecto: tracker, app Android, rotor, gateway y display).</p>
<p><a class="btn-donate" href="https://paypal.me/ea7jrs" target="_blank" rel="noopener" title="paypal.me/ea7jrs"><svg xmlns="http://www.w3.org/2000/svg" width="18" height="18" viewBox="0 0 24 24" fill="currentColor" aria-hidden="true"><path d="M15.607 4.653H8.941L6.645 19.251H1.82L4.862 0h7.995c3.754 0 6.375 2.294 6.473 5.513-.648-.478-2.105-.86-3.722-.86m6.57 5.546c0 3.41-3.01 6.853-6.958 6.853h-2.493L11.595 24H6.74l1.845-11.538h3.592c4.208 0 7.346-3.634 7.153-6.949a5.24 5.24 0 0 1 2.848 4.686M9.653 5.546h6.408c.907 0 1.942.222 2.363.541-.195 2.741-2.655 5.483-6.441 5.483H8.714Z"/></svg>Donate · PayPal.me</a></p>
<p class="mut">Compatible con Hamlib (rotctld, rigctld), Yaesu GS-232A/B, SPID Rot2Prog y EasyComm II; CAT: Icom CI-V, Yaesu, Kenwood / Elecraft, SDRconnect (SDRplay) y rigctl. Librerías: NimBLE-Arduino, RadioLib, ArduinoJson; en la Raspberry Pi, rotctld de Hamlib. Licencia GPL-3.0-or-later.</p></div>
</div></div>
<div id="satModal" style="display:none;position:fixed;inset:0;background:rgba(0,0,0,.55);z-index:50;align-items:center;justify-content:center;padding:16px">
<div style="background:var(--card);border:1px solid var(--bd);border-radius:12px;max-width:430px;width:100%;max-height:82vh;display:flex;flex-direction:column">
<div style="display:flex;align-items:center;justify-content:space-between;padding:12px 16px;border-bottom:1px solid var(--bd)"><b>Elegir satélite</b><button onclick="satClose()" style="padding:4px 10px">×</button></div>
<div style="padding:10px 16px 6px"><input id="satSearch" placeholder="Buscar…" oninput="satRender()" style="width:100%"></div>
<div style="padding:0 16px 8px"><div id="satChips" style="display:flex;gap:6px;flex-wrap:wrap"></div></div>
<div id="satList" style="overflow:auto;padding:0 8px 6px"></div>
<div style="display:flex;justify-content:space-between;align-items:center;gap:8px;padding:10px 16px;border-top:1px solid var(--bd)"><span id="satMeta" class="mut" style="font-size:12px"></span><button onclick="satUpdate()" style="padding:6px 10px">Actualizar TLE</button></div>
</div></div>
<script>
const $=id=>document.getElementById(id);let pos={},lim={maxAz:360};
// Preferencias de vista (guardadas en el navegador, como el aspecto): formato de coordenadas y unidades.
function gP(k,d){try{var v=localStorage.getItem(k);if(v)return v}catch(e){}return d}
function coordPref(){return gP('rotor-coord','dec')}
function unitPref(){return gP('rotor-units','metric')}
function z2(n){n=''+n;return n.length<2?'0'+n:n}
function dms(v,P,N,dw){var h=v<0?N:P;v=Math.abs(v);var d=Math.floor(v),m=(v-d)*60,s=(m-Math.floor(m))*60;m=Math.floor(m);s=Math.round(s*100)/100;if(s>=60){s-=60;m++}if(m==60){m=0;d++}d=''+d;while(d.length<dw)d='0'+d;var ss=s.toFixed(2);if(s<10)ss='0'+ss;return d+'°'+z2(m)+"'"+ss+'"'+h}
function ddm(v,P,N,dw){var h=v<0?N:P;v=Math.abs(v);var d=Math.floor(v),m=(v-d)*60;d=''+d;while(d.length<dw)d='0'+d;return d+'°'+(m<10?'0':'')+m.toFixed(4)+"'"+h}
function fmtLL(la,lo){var f=coordPref();if(f=='dms')return dms(la,'N','S',2)+' '+dms(lo,'E','W',3);if(f=='ddm')return ddm(la,'N','S',2)+' '+ddm(lo,'E','W',3);return la.toFixed(6)+', '+lo.toFixed(6)}
function fmtAlt(m){return unitPref()=='metric'?Math.round(m)+' m':Math.round(m*3.28084)+' ft'}
function fmtDist(km){var u=unitPref();if(u=='imperial')return (km*0.621371).toFixed(km<16?2:1)+' mi';if(u=='nautical')return (km*0.539957).toFixed(km<16?2:1)+' NM';return km<1?Math.round(km*1000)+' m':km.toFixed(km<16?2:1)+' km'}
// Locator Maidenhead de 8 caracteres (subcuadrícula extendida), calculado de lat/lon.
function loc8(la,lo){lo+=180;la+=90;var A=65,a=97,s='';s+=String.fromCharCode(A+Math.floor(lo/20));s+=String.fromCharCode(A+Math.floor(la/10));s+=''+Math.floor((lo%20)/2);s+=''+Math.floor(la%10);s+=String.fromCharCode(a+Math.floor((lo%2)*12));s+=String.fromCharCode(a+Math.floor((la%1)*24));s+=''+Math.floor((lo%2)*12%1*10);s+=''+Math.floor((la%1)*24%1*10);return s}
async function api(lines){const r=await fetch('/api',{method:'POST',body:lines.map(o=>JSON.stringify(o)).join('\n')+'\n'});if(!r.ok)throw r.status;return r.json()}
async function cmd(o){try{const r=await api([o]);const e=r.find(x=>x.e=='err');if(e)alert(e.c+': '+e.m)}catch(e){}}
// La columna derecha (GPS + Objetivo) se apila y se oculta si no hay ninguno, para alinearse con Posición y Mando.
function rcSync(){var g=$('gpsc'),t=$('trkc'),r=$('rightcol');if(r)r.style.display=((g&&g.style.display!=='none')||(t&&t.style.display!=='none'))?'flex':'none'}
// Ventana de ajustes por categorias (GPS, Antena, Estacion, Vista, Configuracion, Calibracion, Acerca de).
// El panel principal se queda con las 4 tarjetas; cada categoria se abre aqui.
function advOpen(id){document.querySelectorAll('#advOvl .adv').forEach(function(x){x.style.display=x.id===id?'':'none'});$('advOvl').style.display='flex';
if(id==='cfgCard')loadCfg();else if(id==='catAntena')antLoad();else if(id==='catEstacion')estLoad();else if(id==='catConn')connLoad();else if(id==='catGps')gpsLoad();else if(id==='catRotor')rotorLoad()}
function advClose(){$('advOvl').style.display='none'}
document.addEventListener('keydown',function(e){if(e.key==='Escape'){advClose();satClose()}});
async function cfgGet(){const r=await api([{c:'cfgget'}]);return JSON.parse(r.map(x=>x.d).join(''))}
async function cfgPut(o){const t=JSON.stringify(o),n=Math.ceil(t.length/180),L=[];for(let i=0;i<n;i++)L.push({c:'cfgset',i,n,d:t.substr(i*180,180)});const r=await api(L);const e=r.find(x=>x.e=='err');alert(e?('Error: '+e.m):'Guardado. Reiniciando…')}
async function antLoad(){try{const r=await api([{c:'antennas'}]);const L=(r[0]&&r[0].list)||[];const s=$('selAnt');s.innerHTML=L.length?L.map(function(a){return '<option value="'+sEsc(a.name)+'">'+sEsc(a.title||a.name)+'</option>'}).join(''):'<option value="">(sin antenas / no es paso a paso)</option>'}catch(e){}try{const c=await cfgGet();if(c.inmarsat&&c.inmarsat.lon!=null&&$('inmLon').value==='')$('inmLon').value=c.inmarsat.lon}catch(e){}ptInfo()}
function antApply(v){if(v&&confirm('¿Cargar la antena «'+v+'» y reiniciar el equipo?'))cmd({c:'antenna',name:v})}
// Ayuda de configuracion del Waveshare Stepper Motor HAT (DIP de microstepping, alimentacion y corriente); solo con motores paso a paso.
// Modelo de apuntado: anadir referencias (Sol/Luna/Inmarsat), ajustar, activar; y auto-pico con el SDR.
async function ptAdd(){var r=await api([{c:'pointadd',target:$('ptRef').value}]);var o=r[0]||{};$('ptOut').textContent=(o.e!='err')?('referencias: '+o.n):('Error: '+({'no position':'sin posición GPS'}[o.m]||o.m||'?'));ptInfo()}
async function ptFit(){var r=await api([{c:'pointfit'}]);var o=r[0]||{};$('ptOut').textContent=(o.e!='err')?('ajustado · '+o.n+' ref · RMS '+o.rms+'°'):('Error: '+({'no points':'no hay referencias'}[o.m]||o.m||'?'));ptInfo()}
function ptClear(){cmd({c:'pointclear'});setTimeout(ptInfo,200)}
function ptEnable(on){cmd({c:'pointset',on:on})}
async function ptInfo(){try{var r=await api([{c:'pointinfo'}]);var o=r[0]||{};$('ptOn').checked=!!o.on}catch(e){}}
async function pkRun(on){var r=await api([{c:'peak',on:on}]);var o=r[0]||{};$('ptOut').textContent=(o.e=='err')?('Error: '+({'no probe (configura peak.host)':'configura la sonda del SDR (peak.host)'}[o.m]||o.m)):(on?'auto-pico en marcha…':'parado')}
// StallGuard del TMC2209: lee SG_RESULT de los ejes para afinar el umbral de homing sensorless.
async function sgRead(){var r=await api([{c:'sg'}]);var o=r[0]||{};var ks=Object.keys(o).filter(function(k){return k!='e'&&k!='c'});$('sgOut').textContent=ks.length?ks.map(function(k){return k.toUpperCase()+': '+o[k]}).join(' · '):'sin TMC2209';}
// Radioastronomia H1: seguir un punto fijo del cielo (RA/Dec J2000 o coordenadas galacticas l/b) con el giro sidereo.
function h1Toggle(){var p=$('h1p');p.style.display=(p.style.display==='none'||!p.style.display)?'':'none'}
function h1Pre(){var v=$('h1pre').value;if(!v)return;var k=v.charAt(0),xy=v.slice(1).split(',');if(k=='g'){$('h1l').value=xy[0];$('h1b').value=xy[1];$('h1ra').value='';$('h1dec').value=''}else{$('h1ra').value=xy[0];$('h1dec').value=xy[1];$('h1l').value='';$('h1b').value=''}}
function h1Track(){var o={c:'track',t:'radec'},ra=parseFloat($('h1ra').value),dec=parseFloat($('h1dec').value),l=parseFloat($('h1l').value),b=parseFloat($('h1b').value);if(!isNaN(l)&&!isNaN(b)){o.l=l;o.b=b;o.name='l'+l+' b'+b}else if(!isNaN(ra)&&!isNaN(dec)){o.ra=ra;o.dec=dec;o.name='RA'+ra.toFixed(1)}else return alert('Escribe RA/Dec o coordenadas galácticas l/b');cmd(o);poll()}
async function drRun(on){var r=await api([{c:'drift',on:on}]);var o=r[0]||{};$('drOut').textContent=(o.e=='err')?('Error: '+({'no position':'sin posición GPS','nothing above horizon':'nada sobre el horizonte'}[o.m]||o.m)):(on?'barrido en marcha…':'parado')}
// Calibracion con Inmarsat: apunta al satelite geoestacionario (GPS) y, tras afinar al maximo de la baliza, fija el cero.
async function inmPoint(fix){var o2={c:'inmarsat',fix:!!fix};var lon=parseFloat($('inmLon').value);if(!isNaN(lon))o2.lon=lon;var r=await api([o2]);var o=r[0]||{};if(o.az!=null&&o.e!='err'){$('inmOut').innerHTML='AZ '+o.az+'° · EL '+o.el+'° · '+o.km+' km'+(fix?' · <span class="okc">cero fijado</span>':' · apuntando');}else{var M={'no position':'sin posición GPS','below horizon':'el satélite está bajo el horizonte','only direct drive':'solo con motores paso a paso'};$('inmOut').textContent='Error: '+(M[o.m]||o.m||'?')+(o.az!=null?' (AZ '+o.az+'° EL '+o.el+'°)':'');}}
// Calibracion de ganancia de los motores paso a paso: marca el punto A, se mueve a mano al B y calcula la reduccion real.
async function calMark(){var r=await api([{c:'calstep',axis:$('calAx').value,mark:true}]);var o=r[0]||{};$('calOut').textContent=(o.e=='ok')?'Punto A marcado. Mueve el eje a mano y escribe los grados girados.':('Error: '+(o.m||'?'))}
async function calGain(apply){var deg=parseFloat($('calDeg').value);if(isNaN(deg)||!deg)return alert('grados A→B');var r=await api([{c:'calstep',axis:$('calAx').value,deg:deg,apply:!!apply}]);var o=r[0]||{};if(o.e=='ok'){$('calOut').innerHTML='gear real ≈ <b>'+o.gear+'</b> ('+o.spd+' pasos/°, '+o.steps+' pasos)'+(apply?' · aplicado, reiniciando…':' <button onclick="calGain(true)">Aplicar</button>')}else{$('calOut').textContent='Error: '+(o.m=='mark first'?'marca antes el punto A':(o.m||'?'))}}
function hatMicro(m){return m==1?'paso completo':'1/'+m}
function hatRender(h){var e=$('hatInfo');if(!e)return;if(!h){e.style.display='none';return}var s='<b>Waveshare Stepper Motor HAT.</b> ';
if(h.dips&&h.dips.software){s+='Microstepping por software (modePins): suelda las 6 resistencias 0 Ω del reverso y pon los 6 DIP a ON.';}
else if(h.dips){var P=[];['az','el'].forEach(function(ax){var a=h.dips[ax];if(!a)return;var d=a.dip,ks=Object.keys(d).sort();var t=ks.map(function(k){return k+(d[k]?' ON':' OFF')}).join(' · ');P.push('motor '+(ax=='az'?'acimut':'elevación')+' ('+t+', '+hatMicro(a.micro)+')');});s+='DIP de microstepping: '+P.join(' — ')+'.';}
s+='<br>Alimentación: '+sEsc(h.supply)+'.<br>Corriente: '+sEsc(h.current)+'.';
e.innerHTML=s;e.style.display='';}
async function estLoad(){try{const c=await cfgGet();$('stCall').value=(c.aprs&&c.aprs.call)||'';$('stLat').value=(c.aprs&&c.aprs.lat)||0;$('stLon').value=(c.aprs&&c.aprs.lon)||0}catch(e){}}
async function estSave(){const c=await cfgGet();c.aprs=c.aprs||{};c.aprs.call=($('stCall').value||'').trim().toUpperCase();c.aprs.lat=parseFloat($('stLat').value)||0;c.aprs.lon=parseFloat($('stLon').value)||0;cfgPut(c)}
// Conectividad: WiFi (placas), Bluetooth (BLE/SPP en la Pi; modo en las placas) y puertos de red. Pi se detecta por c.hamlib.
async function connLoad(){try{const c=await cfgGet();const pi=!!c.hamlib,w=c.wifi||{},n=c.net||{},bt=c.bt||{};
$('cnWifiFw').style.display=w.ssid!==undefined?'':'none';$('cnWifiPi').style.display=pi?'':'none';
if(w.ssid!==undefined){$('cnMode').value=''+(w.mode||0);$('cnSsid').value=w.ssid||'';$('cnPass').value='';$('cnApPass').value='';$('cnNtp').value=w.ntp||''}
$('cnBtPi').style.display=(bt.ble!==undefined)?'':'none';$('cnBtFw').style.display=(bt.mode!==undefined)?'':'none';
if(bt.ble!==undefined){$('cnBle').checked=bt.ble!==false;$('cnSpp').checked=!!bt.spp}
if(bt.mode!==undefined)$('cnBtMode').value=''+(bt.mode||0);
$('cnRot').checked=n.rotctld!==false;$('cnRotPort').value=n.rotctldPort||4533;$('cnApiPort').value=n.apiPort||4534;
$('cnWebRow').style.display=(n.webPort!==undefined)?'':'none';if(n.webPort!==undefined)$('cnWebPort').value=n.webPort}catch(e){}}
async function connSave(){const c=await cfgGet();c.net=c.net||{};c.bt=c.bt||{};
if(c.wifi&&c.wifi.ssid!==undefined){c.wifi.mode=parseInt($('cnMode').value)||0;c.wifi.ssid=$('cnSsid').value;if($('cnPass').value)c.wifi.pass=$('cnPass').value;if($('cnApPass').value)c.wifi.apPass=$('cnApPass').value;c.wifi.ntp=$('cnNtp').value}
if(c.bt.ble!==undefined){c.bt.ble=$('cnBle').checked;c.bt.spp=$('cnSpp').checked}
if(c.bt.mode!==undefined)c.bt.mode=parseInt($('cnBtMode').value)||0;
c.net.rotctld=$('cnRot').checked;c.net.rotctldPort=parseInt($('cnRotPort').value)||4533;c.net.apiPort=parseInt($('cnApiPort').value)||4534;
if(c.net.webPort!==undefined)c.net.webPort=parseInt($('cnWebPort').value)||c.net.webPort;cfgPut(c)}
async function gpsLoad(){try{const c=await cfgGet(),g=c.gps||{};if(c.hamlib){$('gpsPi').style.display='';$('gpsEsp').style.display='none';$('gpOn').checked=!!g.on;$('gpHost').value=g.host||'127.0.0.1';$('gpPort').value=g.port||2947;$('gpHold').checked=g.hold!==false;$('gpHS').value=g.holdStart!=null?g.holdStart:0.97;$('gpHP').value=g.holdStop!=null?g.holdStop:0.5;$('gpHM').value=g.holdM!=null?g.holdM:15;$('gpUbx').value=g.ublox||'';$('gpSC').value=g.staticHoldCms!=null?g.staticHoldCms:20;$('gpSD').value=g.staticHoldDistM!=null?g.staticHoldDistM:2}else{$('gpsEsp').style.display='';$('gpsPi').style.display='none';var ln=c.lan||{};$('gpEOn').checked=!!g.on;$('gpEUart').value=''+(g.uart||1);$('gpERx').value=g.rx!=null?g.rx:'';$('gpETx').value=g.tx!=null?g.tx:-1;$('gpEBaud').value=g.baud||9600;$('gpEUbx').value=g.ublox||'';$('gpESC').value=g.holdCms!=null?g.holdCms:80;$('gpESD').value=g.holdM!=null?g.holdM:10;$('gpEHold').checked=ln.hold!==false;$('gpEHS').value=ln.holdStart!=null?ln.holdStart:0.97;$('gpEHP').value=ln.holdStop!=null?ln.holdStop:0.5;$('gpEHM').value=ln.holdM!=null?ln.holdM:15}}catch(e){}}
async function gpsSave(){const c=await cfgGet();c.gps=c.gps||{};if(c.hamlib){c.gps.on=$('gpOn').checked;c.gps.host=($('gpHost').value||'127.0.0.1').trim();c.gps.port=parseInt($('gpPort').value)||2947;c.gps.hold=$('gpHold').checked;c.gps.holdStart=parseFloat($('gpHS').value)||0.97;c.gps.holdStop=parseFloat($('gpHP').value)||0.5;c.gps.holdM=parseFloat($('gpHM').value)||15;c.gps.ublox=$('gpUbx').value;c.gps.staticHoldCms=parseInt($('gpSC').value)||0;c.gps.staticHoldDistM=parseInt($('gpSD').value)||0}else{c.gps.on=$('gpEOn').checked;c.gps.uart=parseInt($('gpEUart').value)||1;c.gps.rx=($('gpERx').value===''?-1:parseInt($('gpERx').value));c.gps.tx=($('gpETx').value===''?-1:parseInt($('gpETx').value));c.gps.baud=parseInt($('gpEBaud').value)||9600;c.gps.ublox=$('gpEUbx').value;c.gps.holdCms=parseInt($('gpESC').value)||0;c.gps.holdM=parseInt($('gpESD').value)||0;c.lan=c.lan||{};c.lan.hold=$('gpEHold').checked;c.lan.holdStart=parseFloat($('gpEHS').value)||0.97;c.lan.holdStop=parseFloat($('gpEHP').value)||0.5;c.lan.holdM=parseFloat($('gpEHM').value)||15}cfgPut(c)}
// Selector de rotor/controlador. En la Raspberry (config con grupo "hamlib"): modelo de Hamlib. En ESP32 (driver numerico): control directo, pasarela serie o rotctld en red.
function rotDrv(){var d=$('selDrv').value;$('rotProto').style.display=d==='1'?'':'none';$('rotRemote').style.display=d==='2'?'':'none'}
function hlSel(v){if(v=='seatel'){$('hlModel').value=2;$('hlDev').value='127.0.0.1:4543';$('hlSpeed').value=9600}else if(v){$('hlModel').value=v}}
async function rotorLoad(){try{const c=await cfgGet();if(c.hamlib){$('rotPi').style.display='';$('rotEsp').style.display='none';var m=c.hamlib.model!=null?c.hamlib.model:1;$('hlModel').value=m;$('hlDev').value=c.hamlib.device||'/dev/ttyUSB0';$('hlSpeed').value=c.hamlib.speed||9600;var dev=($('hlDev').value||'').trim();$('selHl').value=(+m==2&&dev=='127.0.0.1:4543')?'seatel':([1,2,601,603,602,202,204,201,901,902,405,403,401].indexOf(+m)>=0?''+m:'');}else{$('rotEsp').style.display='';$('rotPi').style.display='none';$('selDrv').value=''+(c.driver!=null?c.driver:0);$('selProto').value=''+((c.serial&&c.serial.proto!=null)?c.serial.proto:1);$('rmHost').value=(c.remote&&c.remote.host)||'';$('rmPort').value=(c.remote&&c.remote.port)||4533;rotDrv();}}catch(e){}}
async function rotorSave(){const c=await cfgGet();if(c.hamlib){c.hamlib.model=parseInt($('hlModel').value)||1;c.hamlib.device=($('hlDev').value||'/dev/ttyUSB0').trim();c.hamlib.speed=parseInt($('hlSpeed').value)||9600;}else{c.driver=parseInt($('selDrv').value)||0;c.serial=c.serial||{};c.serial.proto=parseInt($('selProto').value)||0;c.remote=c.remote||{};c.remote.host=($('rmHost').value||'').trim();c.remote.port=parseInt($('rmPort').value)||4533;}cfgPut(c)}
// Selector de satelite: lista del API (nombre, az/el, proximo paso), buscar, elegir (track sat) y actualizar TLE.
var SATS=[],SATF=[],SATGROUPS=[],SATGRP='',SATACT=false;
function sEsc(s){return (s+'').replace(/&/g,'&amp;').replace(/</g,'&lt;').replace(/>/g,'&gt;')}
function satHM(ts){var d=new Date(ts*1000);return ('0'+d.getUTCHours()).slice(-2)+':'+('0'+d.getUTCMinutes()).slice(-2)+'Z'}
function satPick(){SATGRP='';SATACT=false;$('satSearch').value='';$('satModal').style.display='flex';satLoad()}
function satClose(){$('satModal').style.display='none'}
async function satLoad(){try{var o=(await api([{c:'sats',grp:SATGRP||undefined,act:SATACT}]))[0]||{};SATS=o.list||[];if(o.groups)SATGROUPS=o.groups;satMeta(o);satChips(o);satRender()}catch(e){$('satList').innerHTML='<p class="bad" style="padding:12px">Satélites no disponibles.</p>'}}
function satMeta(o){var m=$('satMeta');if(o.haspos===false){m.innerHTML='<span class="bad">sin posición propia (GPS o red)</span>';return}var age=o.updated?Math.round((Date.now()/1000-o.updated)/3600):null;var act=o.amsat?(' · '+(o.nactive||0)+' activos (AMSAT)'):'';m.textContent=(o.n||0)+' sat · TLE '+(o.updated?('hace '+age+' h'):'sin descargar')+act}
function satChipHtml(txt,on,js){return '<span onclick="'+js+'" style="cursor:pointer;font-size:12px;border-radius:20px;padding:4px 11px;'+(on?'color:#fff;background:var(--acc)':'color:var(--fg);background:var(--btn)')+'">'+txt+'</span>'}
function satChips(o){var h=satChipHtml('Todos',SATGRP===''&&!SATACT,"satCat('')");for(var i=0;i<SATGROUPS.length;i++){var g=SATGROUPS[i];h+=satChipHtml(sEsc(g[1]),SATGRP===g[0],"satCat('"+g[0]+"')")}if(o.amsat!==false)h+=satChipHtml('Activos',SATACT,'satAct()');$('satChips').innerHTML=h}
function satCat(g){SATGRP=(SATGRP===g?'':g);satLoad()}
function satAct(){SATACT=!SATACT;satLoad()}
function satRender(){var q=($('satSearch').value||'').toUpperCase();SATF=SATS.filter(function(s){return s.name.toUpperCase().indexOf(q)>=0});var h='';for(var i=0;i<SATF.length;i++){var s=SATF[i];var when=s.up?'<span class="okc">ahora</span>':(s.aos?satHM(s.aos):'—');var mx=s.maxel!=null?' · máx '+s.maxel+'°':'';var dot=s.act?'<span class="okc">● </span>':'';h+='<div onclick="satSel('+i+')" style="display:flex;justify-content:space-between;align-items:center;gap:10px;padding:9px 8px;border-top:1px solid var(--bd);cursor:pointer"><span>'+dot+sEsc(s.name)+'</span><span class="mut" style="font-size:12px;white-space:nowrap">'+when+mx+'</span></div>'}$('satList').innerHTML=h||'<p class="mut" style="padding:12px">Sin satélites. Prueba otra categoría o «Actualizar TLE».</p>'}
async function satSel(i){var s=SATF[i];if(!s)return;satClose();await cmd({c:'track',t:'sat',id:s.name});poll()}
async function satUpdate(){$('satMeta').textContent='Actualizando TLE…';await cmd({c:'tle'});setTimeout(satLoad,5000)}
async function doUpdate(){if(!confirm('¿Actualizar el software del rotor desde GitHub y reiniciar? La caja se reiniciará y tardará 1-2 minutos.'))return;$('updMsg').textContent='Actualizando… la caja se reiniciará; espera 1-2 min y recarga la página (Ctrl-Shift-R).';await cmd({c:'update'})}
function go(){const a=parseFloat($('gaz').value),e=parseFloat($('gel').value);if(isNaN(a))return;const o={c:'pos',az:a};if(!isNaN(e))o.el=e;cmd(o)}
function cal(p){const d=parseFloat($('cdeg').value);if(isNaN(d))return alert('grados');cmd({c:'cal',axis:$('cax').value,pt:p,deg:d})}
function here(){const d=parseFloat($('cdeg').value);if(isNaN(d))return alert('grados');cmd({c:'here',axis:$('cax').value,deg:d})}
document.querySelectorAll('[data-m]').forEach(b=>{const s=()=>cmd({c:'move',d:b.dataset.m}),t=()=>cmd({c:'stop'});
b.addEventListener('pointerdown',s);b.addEventListener('pointerup',t);b.addEventListener('pointerleave',e=>{if(e.buttons)t()})});
// Esfera con el estilo de sat-aprs, la app y el Display: graduada cada 5°, números cada 30, N roja, objetivo ámbar,
// aguja azul con contrapeso que gira por el lado corto, topes y solape sobre el borde
let acc=null,shown=null,raf=0;
function draw(){if(pos.az!=null){acc=acc==null?pos.az:acc+((((pos.az-acc)%360)+540)%360)-180;if(shown==null)shown=acc}if(!raf)raf=requestAnimationFrame(frame)}
function frame(){raf=0;if(acc!=null){const d=acc-shown;shown+=Math.abs(d)<.05?d:d*.12;if(Math.abs(acc-shown)>.05)raf=requestAnimationFrame(frame)}paint()}
function paint(){const c=$('cmp'),q=window.devicePixelRatio||1,W=260;if(c.width!=W*q){c.width=c.height=W*q;c.style.width=c.style.height=W+'px'}
const x=c.getContext('2d');x.setTransform(q,0,0,q,0,0);x.clearRect(0,0,W,W);const C=W/2,s=(W/2-4)/106;
const P=(a,r,sd=0)=>{const k=a*Math.PI/180,ux=Math.sin(k),uy=-Math.cos(k);return[C+(r*ux-sd*uy)*s,C+(r*uy+sd*ux)*s]};
const L=(a,r0,r1,w,col,dash)=>{const[p,q2]=[P(a,r0),P(a,r1)];x.strokeStyle=col;x.lineWidth=w*s;x.lineCap=dash?'butt':'round';x.setLineDash(dash?dash.map(v=>v*s):[]);x.beginPath();x.moveTo(...p);x.lineTo(...q2);x.stroke();x.setLineDash([])};
const T=(pts,fill,stroke,w)=>{x.beginPath();x.moveTo(...pts[0]);pts.slice(1).forEach(p=>x.lineTo(...p));x.closePath();if(fill){x.fillStyle=fill;x.fill()}if(stroke){x.strokeStyle=stroke;x.lineWidth=w*s;x.lineJoin='round';x.stroke()}};
const g=x.createRadialGradient(C,C-.16*106*s,0,C,C-.16*106*s,138*s);g.addColorStop(0,'#16283a');g.addColorStop(1,'#060b14');
x.fillStyle=g;x.beginPath();x.arc(C,C,106*s,0,7);x.fill();x.strokeStyle='#334155';x.lineWidth=2*s;x.stroke();
x.strokeStyle='#1e293b';x.lineWidth=1*s;x.beginPath();x.arc(C,C,62*s,0,7);x.stroke();
const arc=(a0,a1,col)=>{x.strokeStyle=col;x.lineWidth=4*s;x.lineCap='butt';x.beginPath();x.arc(C,C,104*s,(a0-90)*Math.PI/180,(a1-90)*Math.PI/180);x.stroke()};
if(lim.maxAz-lim.minAz<360)arc(lim.maxAz,lim.minAz+360,'rgba(248,113,113,.7)');if(lim.maxAz>360)arc(0,lim.maxAz-360,'#ff9800');
for(let a=0;a<360;a+=5){const M=a%30==0,m=a%10==0;L(a,M?90:m?94:97,103,M?2:1,M?'#e2e8f0':m?'#94a3b8':'#475569')}
x.textAlign='center';x.textBaseline='middle';
for(let a=0;a<360;a+=30){const k={0:'N',90:'E',180:'S',270:'W'}[a];const[px,py]=P(a,k?76:78);x.font=k?`700 ${17*s}px sans-serif`:`500 ${11*s}px ui-monospace,monospace`;x.fillStyle=a==0?'#f87171':k?'#f1f5f9':'#94a3b8';x.fillText(k||a,px,py)}
if(pos.taz!=null){const t=pos.taz%360;L(t,14,88,1.5,'#fbbf24',[3,5]);T([P(t,91),P(t,105,-7),P(t,105,7)],'#fbbf24','#060b14',1)}
if(shown!=null){const a=shown;T([P(a,0,-5),P(a,-34),P(a,0,5)],'#475569');
const[l0,r0]=[P(a,0,-7),P(a,0,7)],gr=x.createLinearGradient(...l0,...r0);gr.addColorStop(0,'#7dd3fc');gr.addColorStop(.5,'#38bdf8');gr.addColorStop(1,'#0284c7');
T([l0,P(a,86),r0],gr,'#e0f2fe',.6);x.globalAlpha=.6;L(a,6,80,.8,'#e0f2fe');x.globalAlpha=1}
x.fillStyle='#0f172a';x.beginPath();x.arc(C,C,9*s,0,7);x.fill();x.strokeStyle='#7dd3fc';x.lineWidth=2*s;x.stroke();x.fillStyle='#7dd3fc';x.beginPath();x.arc(C,C,3*s,0,7);x.fill()}
async function poll(){try{const r=await api([{c:'get'}]);pos=r[0];$('az').textContent=pos.az.toFixed(2);
if(pos.el!=null){$('el').textContent=pos.el.toFixed(2)}else $('elbox').style.display='none';
$('tgt').textContent=pos.taz!=null?('→ '+pos.taz.toFixed(1)+(pos.tel!=null?' / '+pos.tel.toFixed(1):'')):'';
$('st').innerHTML=(pos.mv?'moviendo · ':'')+'<span class="f '+(pos.f=='OK'?'okc':'bad')+'">'+pos.f+'</span>'+(pos.maz!=null&&pos.maz>=360?' · solape':'')+(pos.wind&&pos.wind.ws!=null?' · viento '+pos.wind.ws+(pos.wind.wg!=null?'/'+pos.wind.wg:'')+' m/s'+(pos.wind.bf!=null?' F'+pos.wind.bf:'')+(pos.wind.lk?' (aparcado)':''):'')+(pos.trk?' · '+({sun:'☀ sol',moon:'☾ luna',p2p:'📡 P2P',sat:'🛰 '+(pos.trk.name||'sat'),radec:'📡 '+(pos.trk.name||'H1'),app:'🎯 '+(pos.trk.name||'app'),ibp:'📻 IBP '+(pos.trk.n||'')}[pos.trk.t]||pos.trk.t)+(pos.trk.below?' (bajo el horizonte)':''):'');
var T=pos.trk;if(T){$('trkc').style.display='';var NM={sun:'☀ Sol',moon:'☾ Luna',p2p:'Estación (P2P)',sat:'🛰 '+(T.name||'SAT'),radec:'📡 '+(T.name||'H1'),app:'🎯 '+(T.name||'Objetivo (app)'),ibp:'📻 Baliza '+(T.n||'IBP')+(T.band?' · '+T.band:'')};$('trkName').textContent=NM[T.t]||T.t;$('trkAz').textContent=T.az!=null?T.az.toFixed(2):'--';$('trkEl').textContent=T.el!=null?T.el.toFixed(2):'--';var ex=(T.t=='radec'&&T.ra!=null?' · RA '+T.ra+'° Dec '+T.dec+'°':(T.km!=null?' · '+fmtDist(T.km):''));if(T.t=='ibp'){ex=T.wait?' · sintoniza una frecuencia IBP':((T.loc?' · '+T.loc:'')+(T.km!=null?' · '+fmtDist(T.km):'')+(T.left!=null?' · '+T.left+' s':'')+(T.lp?' · camino largo':''))}if(T.t=='sat'){ex+=(T.maxel!=null?' · máx '+T.maxel+'°':'')+(T.los?' · LOS '+T.los:'')}$('trkInfo').innerHTML=T.below?('<span class="bad">bajo el horizonte, esperando</span>'):('<span class="okc">siguiendo</span>'+ex);}else $('trkc').style.display='none';window.ibpOn=!!(T&&T.t=='ibp');if(window.ibpOn&&$('ibpst'))$('ibpst').textContent='IBP: '+(T.wait?'sintoniza una frecuencia IBP':(T.n+' · '+(T.band||'')+' · '+T.az+'° · '+(T.left!=null?T.left+' s':'')+(T.lp?' · largo':'')));rcSync();
$('aprs').textContent=pos.aprs?('APRS: '+pos.aprs):'';
var H=pos.hdg;if(H&&H.v!=null){$('hdgInfo').style.display='';$('hdgInfo').innerHTML='Rumbo '+H.v.toFixed(1)+'°'+(H.dec!=null?' · decl '+(H.dec>=0?'+':'')+H.dec+'°':'')+(H.on?' · <span class="okc">azimut verdadero</span>':'')+(H.old?' · <span class="bad">rumbo viejo</span>':'');}else $('hdgInfo').style.display='none';
var AT=pos.att;if(AT&&AT.r!=null){$('attInfo').style.display='';$('attInfo').innerHTML='Escora '+AT.r.toFixed(1)+'° · cabeceo '+AT.p.toFixed(1)+'°'+(AT.y?' · giro '+AT.y.toFixed(1)+'°':'')+(AT.lvl?' · <span class="okc">nivelando (cross-level)</span>':'')+(AT.old?' · <span class="bad">actitud vieja</span>':'');}else $('attInfo').style.display='none';
if(pos.peak&&$('ptOut')){var pk=pos.peak;$('ptOut').textContent=pk.running?('auto-pico… '+(pk.n||0)+' lecturas'):(pk.done?('pico: Δaz '+(pk.daz!=null?pk.daz:'?')+'° Δel '+(pk['del']!=null?pk['del']:'?')+'°'+(pk.err?' ('+pk.err+')':'')):'');}
if(pos.drift&&$('drOut')){var dp=pos.drift;$('drOut').textContent=dp.running?('barrido '+(dp.i||0)+'/'+(dp.n||0)+(dp.dec!=null?' · dec '+dp.dec+'°':'')):(dp.done?('barrido terminado'+(dp.err?' ('+dp.err+')':'')):'');}
draw()}catch(e){$('st').textContent='sin conexión'}}
async function raw(){try{const r=await api([{c:'raw'}]);$('raz').textContent=r[0].az!=null?r[0].az.toFixed(0):'-';$('rel').textContent=r[0].el!=null?r[0].el.toFixed(0):'-';$('ru').textContent=r[0].unit||''}catch(e){}}
async function loadCfg(){const r=await api([{c:'cfgget'}]);$('cfg').value=JSON.stringify(JSON.parse(r.map(x=>x.d).join('')),null,1)}
async function saveCfg(){let t;try{t=JSON.stringify(JSON.parse($('cfg').value))}catch(e){return alert('JSON no válido')}
const n=Math.ceil(t.length/180),L=[];for(let i=0;i<n;i++)L.push({c:'cfgset',i,n,d:t.substr(i*180,180)});
const r=await api(L);const e=r.find(x=>x.e=='err');alert(e?('Error: '+e.m):'Guardado. Reiniciando...')}
let cat=null;const MODES=[['LSB','LSB'],['USB','USB'],['CW','CW'],['FM','FM'],['AM','AM'],['DIG','PKTUSB']];
const fq=f=>{const s=String(Math.round(f||0));return s.replace(/\B(?=(\d{3})+(?!\d))/g,'.')};
function catInit(){$('catc').style.display='';$('cmodes').innerHTML=MODES.map(([l,m])=>`<button data-cm="${m}" onclick="cmd({c:'catset',m:'${m}'})">${l}</button>`).join('');
const p=$('cptt');p.addEventListener('pointerdown',()=>cmd({c:'catset',ptt:true}));p.addEventListener('pointerup',()=>cmd({c:'catset',ptt:false}));p.addEventListener('pointerleave',e=>{if(e.buttons)cmd({c:'catset',ptt:false})});
catPoll();setInterval(catPoll,1000);memLoad();swPoll();setInterval(()=>{if(!swd||swd.run)swPoll()},2000)}
async function catPoll(){try{const r=await api([{c:'cat'}]);cat=r[0];if(cat.e!='cat')return;$('crig').textContent=cat.rig||'';$('cf').textContent=cat.l&&cat.f?fq(cat.f):'---.---.---';
$('cm').textContent=' '+(cat.m||'')+(cat.v?' · VFO '+cat.v:'');$('cp').innerHTML=cat.ptt?' <b class="bad">TX</b>':' RX';$('cl').innerHTML=cat.l?'':' <span class="bad">sin enlace</span>';
smSet(cat.sm);$('ctx').textContent=cat.tf?('↑ '+fq(cat.tf)):'';$('ctn').textContent=cat.tn?((cat.tf?' · ':'')+'CTCSS '+cat.tn.toFixed(1)+' Hz'):'';
const t=cat.tr||{};$('ctr').textContent=t.on&&t.en?(' · siguiendo '+(t.n||'')+' (Doppler '+(t.dop/1000).toFixed(1)+' kHz)'):'';$('ctrk').textContent=t.en?'Seguir: sí':'Seguir: no';
$('cptt').disabled=!cat.pa;document.querySelectorAll('[data-cm]').forEach(b=>b.style.outline=b.dataset.cm==cat.m?'2px solid var(--acc)':'');catX()}catch(e){}}
function catF(){const v=parseFloat($('cfi').value);if(!(v>0))return;cmd({c:'catset',f:Math.round(v*1e6)})}
function catT(n){if(!cat||!cat.f)return;const s=+$('cst').value;cmd({c:'catset',f:(Math.floor(cat.f/s)+n)*s+(n<0&&cat.f%s?s:0)})}
function catTrk(){cmd({c:'cattrack',on:!(cat&&cat.tr&&cat.tr.en)})}
let mems=null,swd=null;const BWS=[500,1800,2400,2700,3000,6000,8000,10000,12500,15000,25000,50000,200000];
function catX(){if(!cat)return;$('csplit').style.outline=cat.sp?'2px solid var(--acc)':'';
if(mems&&mems.bands&&!$('cbands').childElementCount)$('cbands').innerHTML=mems.bands.map(b=>`<button data-cb="${b}" onclick="cmd({c:'catset',band:'${b}'})">${b}</button>`).join('');
document.querySelectorAll('[data-cb]').forEach(b=>b.style.outline=b.dataset.cb==cat.band?'2px solid var(--acc)':'');
if(cat.bw){$('cbwr').style.display='';if(!$('cbw').childElementCount)$('cbw').innerHTML=BWS.map(v=>`<option value="${v}">${(v/1000).toLocaleString('es')} kHz</option>`).join('');$('cbw').value=cat.bw}
if(!(window.ibpOn))$('ibpst').textContent=cat.ibp?('En el aire: '+cat.ibp):'IBP: sintoniza 14.100 / 18.110 / 21.150 / 24.930 / 28.200'}
async function memLoad(){try{const r=await api([{c:'mem'}]);if(r[0].e=='mem'){mems=r[0];memShow()}}catch(e){}}
async function memOp(o){try{const r=await api([Object.assign({c:'mem'},o)]);const e=r.find(x=>x.e=='err');if(e){alert('mem: '+e.m);return}mems=r[0];memShow()}catch(e){}}
function memShow(){const l=(mems&&mems.l)||[];$('cmem').innerHTML=l.length?l.map((m,i)=>`<div class="row"><button style="flex:1;text-align:left" onclick="memOp({op:'go',i:${i}})"><b>${(m.n||'').replace(/</g,'&lt;')}</b> <span class="mut">${fq(m.f)} ${m.m||''}${m.tf?' ↑'+fq(m.tf):''}${m.t?' · '+m.t+' Hz':''}</span></button><button onclick="if(confirm('¿Borrar?'))memOp({op:'del',i:${i}})">×</button></div>`).join(''):'Sin memorias';catX()}
function swRun(on){if(!on){cmd({c:'sweep',on:false});return}cmd({c:'sweep',on:true,from:+$('swf').value,to:+$('swt').value,step:+$('sws').value})}
function swGo(){if(swd&&swd.best!=null)cmd({c:'pos',az:swd.best})}
async function swPoll(){try{const r=await api([{c:'sweep'}]);const d=r[0];if(d.e!='sweep')return;swd=d;swDraw(d);
$('swst').textContent=d.run?('Barrido '+(d.i+1)+' / '+d.n+' · '+(d.az!=null?d.az+'°':'')):(d.best!=null?('Máximo '+d.best.toLocaleString('es')+'° ('+(d.db>=0?'+':'')+d.db.toLocaleString('es')+' dB S9)'):(d.n?'Sin lecturas del S-meter':'Barrido: el S-meter en cada punto del giro'));
$('swgo').disabled=d.run||d.best==null;$('swcsv').style.display=(!d.run&&d.best!=null)?'':'none'}catch(e){}}
function swDraw(d){const c=$('swc'),x=c.getContext('2d'),W=c.width,R=W/2-18,C=W/2;x.clearRect(0,0,W,W);x.strokeStyle='#2a3a4a';x.lineWidth=1;
for(let k=1;k<=3;k++){x.beginPath();x.arc(C,C,R*k/3,0,7);x.stroke()}for(let a=0;a<360;a+=30){const r=a*Math.PI/180;x.beginPath();x.moveTo(C,C);x.lineTo(C+Math.sin(r)*R,C-Math.cos(r)*R);x.stroke()}
x.fillStyle='#e74c3c';x.font='12px sans-serif';x.textAlign='center';x.fillText('N',C,12);const p=(d.pts||[]).filter(q=>q[1]!=null);if(!p.length)return;
let lo=Math.min(...p.map(q=>q[1])),hi=Math.max(...p.map(q=>q[1]));if(hi-lo<3)lo=hi-3;x.strokeStyle='#28b5e1';x.fillStyle='#28b5e1';x.lineWidth=2.5;x.beginPath();let f=1;
for(const q of d.pts){if(q[1]==null){f=1;continue}const r=R*(.1+.9*(q[1]-lo)/(hi-lo)),a=q[0]*Math.PI/180,X=C+Math.sin(a)*r,Y=C-Math.cos(a)*r;if(f){x.moveTo(X,Y);f=0}else x.lineTo(X,Y)}x.stroke();
if(d.best!=null){const a=d.best*Math.PI/180;x.strokeStyle='#3ce68a';x.beginPath();x.moveTo(C,C);x.lineTo(C+Math.sin(a)*R,C-Math.cos(a)*R);x.stroke()}}
async function info(){try{const r=await api([{c:'info'}]);const i=r[0];lim=i.lim;$('ver').textContent=i.ver;$('buildInfo').textContent=`Rotor ${i.ver} · ${i.board} (${i.chip})`;$('hdr').textContent=i.name+' · '+i.call;
var g=i.gps;if(g&&((i.caps&&i.caps.gps)||g.lines!=null)){$('gpsc').style.display='';var ok,st;if(g.fix!=null){var fx=g.fix>=3?'3D':g.fix>=2?'2D':'sin fix';ok=g.fix>=2;st='● '+fx+(g.pps?' · PPS':'')+' · '+(g.sats!=null?g.sats:'?')+'/'+(g.seen!=null?g.seen:'?')+' sat';}else{ok=g.lat!=null;st='● u-blox'+(g.lines!=null?' · '+g.lines+' NMEA':'')+(g.lat!=null?'':' · sin posición');}$('gstat').className='mut '+(ok?'okc':'bad');$('gstat').textContent=st+(g.held?' · fijo':'');if(g.lat!=null){$('gpos').textContent=fmtLL(g.lat,g.lon);$('gmeta').innerHTML=(g.alt!=null?fmtAlt(g.alt)+' · ':'')+'<span class="f" style="color:var(--acc)">'+loc8(g.lat,g.lon)+'</span>';if(window.TEMA)TEMA.pos(g.lat,g.lon);}else{$('gpos').textContent='sin posición';$('gmeta').textContent='';}}else $('gpsc').style.display='none';rcSync();
$('updRow').style.display=(i.caps&&i.caps.update)?'':'none';hatRender(i.hat);if(i.cat&&!cat)catInit();$('info').textContent=`${i.board} (${i.chip}) · mando: ${i.drv} · IP ${i.ip} · rotctld ${i.rotctld||'off'} · rigctld ${i.rigctld||'off'} · rango AZ ${i.lim.minAz}–${i.lim.maxAz}, EL ${i.lim.minEl}–${i.lim.maxEl}`;if(i.caps&&i.caps.sd&&i.sd&&i.sd.on){const r=$('sdrow');r.style.display='';r.innerHTML=i.sd.ok?`microSD: ${i.sd.freeMB} MB libres · ${i.sd.lines} líneas · <a href="/sd" target="_blank">registro de movimientos</a>`:'microSD: sin tarjeta'}}catch(e){}}
function hdrMenu(btnId,menuId){var b=$(btnId),m=$(menuId);if(!b)return null;
b.addEventListener('click',function(e){e.stopPropagation();var open=m.classList.contains('open');document.querySelectorAll('.thm .menu.open').forEach(function(x){x.classList.remove('open')});document.querySelectorAll('.thm>button').forEach(function(x){x.setAttribute('aria-expanded','false')});if(!open){m.classList.add('open');b.setAttribute('aria-expanded','true')}});
return {b:b,m:m}}
function themeInit(){
var L={sistema:'Auto',claro:'Claro',oscuro:'Oscuro'};
var t=hdrMenu('themeBtn','themeMenu');
if(t){var p=function(){var k=TEMA.modo();t.b.textContent='◐ '+L[k];t.m.querySelectorAll('button[data-t]').forEach(function(x){x.classList.toggle('on',x.dataset.t===k)})};
t.m.addEventListener('click',function(e){var x=e.target.closest('button[data-t]');if(!x)return;TEMA.poner(x.dataset.t);p();t.m.classList.remove('open');t.b.setAttribute('aria-expanded','false')});p()}
var c=hdrMenu('cfgBtn','cfgMenu');
if(c){var sc=$('selCoord'),su=$('selUnits');
if(sc){sc.value=coordPref();sc.addEventListener('change',function(){try{localStorage.setItem('rotor-coord',sc.value)}catch(e){}info();poll()})}
if(su){su.value=unitPref();su.addEventListener('change',function(){try{localStorage.setItem('rotor-units',su.value)}catch(e){}info();poll()})}
c.m.querySelectorAll('button[data-adv]').forEach(function(btn){btn.addEventListener('click',function(){c.m.classList.remove('open');c.b.setAttribute('aria-expanded','false');advOpen(btn.dataset.adv)})})}
document.addEventListener('click',function(e){if(e.target.closest('.thm'))return;document.querySelectorAll('.thm .menu.open').forEach(function(x){x.classList.remove('open')});document.querySelectorAll('.thm>button').forEach(function(x){x.setAttribute('aria-expanded','false')})});
}
themeInit();info();poll();setInterval(poll,1000);setInterval(info,5000);setInterval(raw,2000);
</script></body></html>)HTML";

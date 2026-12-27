/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ Rotor. GPL-3.0-or-later (ver LICENSE).
 */

#pragma once
// WebUI: una sola pagina para las placas y la Raspberry Pi (raspberrypi/aprs_lora_plus_rotor/web.py la saca de aqui).
// Como la del tracker APRS LoRa+: categorias a la izquierda y un solo boton Guardar arriba (lee la configuracion, le pone los
// cambios y reinicia). Las categorias de mando son las del menu ⚙ de la pantalla. Habla el protocolo JSON de la app (POST /api).

static const char WEB_PAGE[] = R"HTML(<!DOCTYPE html>
<html lang="es"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><meta name="mobile-web-app-capable" content="yes"><meta name="apple-mobile-web-app-capable" content="yes"><meta name="apple-mobile-web-app-status-bar-style" content="black">
<title>APRS LoRa+ Rotor</title>
<style>
/* Aspecto claro / oscuro / automatico, como las demas WebUI de EA7JRS; se guarda en el navegador */
:root{--bg:#f6f7f9;--card:#ffffff;--fg:#1b1f24;--mut:#5b6670;--acc:#0b6bcb;--red:#cf222e;--ok:#1a7f37;--btn:#eef1f4;--bd:#d8dde3;--inp:#ffffff;--sel:#b26a00}
:root[data-tema="oscuro"],:root[data-tema="rojo"],:root[data-tema="verde"],:root[data-tema="azul"]{--bg:#131A22;--card:#18222D;--fg:#E8EEF3;--mut:#9FB0BF;--acc:#28B5E1;--red:#FF6B6B;--ok:#3CE68A;--btn:#1E2A36;--bd:#263443;--inp:#0f151c;--sel:#FFB347}
/* Nocturno / táctico: la paleta oscura entera (también la esfera, el logo y las barras) pasada a un solo color y con menos luz,
   para no perder la visión nocturna. El filtro va en la raíz: lo fijo (ventanas, cabecera) sigue en su sitio. */
:root[data-tema="rojo"]{filter:url(#fRojo);background:#000}
:root[data-tema="verde"]{filter:url(#fVerde);background:#000}
:root[data-tema="azul"]{filter:url(#fAzul);background:#000}
.thm .menu hr{border:0;border-top:1px solid var(--bd);margin:4px 0}
*{box-sizing:border-box}body{margin:0;font-family:system-ui,sans-serif;background:var(--bg);color:var(--fg)}
/* Cabecera como la del tracker APRS LoRa+ y la pantalla: logo, "APRS LoRa+" y debajo "Rotor" con la version; Guardar a la derecha */
header{background:#131a22;border-bottom:2px solid transparent;border-image:linear-gradient(90deg,#3ce68a,#28b5e1) 1;height:56px;display:flex;align-items:center;gap:10px;padding:0 14px;position:sticky;top:0;z-index:10}
header .logo{height:38px;width:38px;flex-shrink:0;border-radius:8px}
header .brand{font-weight:600;color:#fff;font-size:1.05rem;display:flex;flex-direction:column;line-height:1.1}
header .brand-sub{font-weight:400;font-size:.68rem;color:#28b5e1}
header .right{margin-left:auto;display:flex;align-items:center;gap:8px;color:#fff;font-size:12px}
header #hdr{opacity:.8;white-space:nowrap;overflow:hidden;text-overflow:ellipsis;max-width:30vw}
.thm{position:relative}
/* el botón de aspecto y Guardar, del mismo tamaño */
.hb,.save{box-sizing:border-box;height:36px;min-width:128px;padding:0 14px;border-radius:8px;font-size:14px;line-height:1;display:inline-flex;align-items:center;justify-content:center;gap:6px;cursor:pointer}
.hb{background:transparent;border:1px solid rgba(255,255,255,.3);color:#fff;font-weight:600}
.thm .menu{display:none;position:absolute;right:0;top:calc(100% + 6px);min-width:11rem;background:var(--card);border:1px solid var(--bd);border-radius:10px;padding:4px;box-shadow:0 10px 30px rgba(0,0,0,.35);z-index:20}
.thm .menu.open{display:block}
.thm .menu button{display:block;width:100%;text-align:left;background:transparent;border:0;border-radius:7px;color:var(--fg);padding:8px 10px;font-size:14px;cursor:pointer}
.thm .menu button:hover{background:var(--btn)}.thm .menu button.on{box-shadow:inset 3px 0 0 var(--acc)}
.save{background:#3ce68a;color:#0b1a12;border:1px solid #3ce68a;font-weight:700;opacity:.5}
.save.hot{opacity:1;box-shadow:0 0 0 3px rgba(60,230,138,.3)}
/* Categorías: columna que se abre con la rueda dentada de la cabecera y se recoge sola a los 10 s sin tocarla */
.hb.ic{min-width:38px;width:38px;height:38px;padding:0;border-radius:999px}
.hb.ic svg{width:16px;height:16px}.hb.ic.on{background:rgba(255,255,255,.14)}
.shell{max-width:1280px;margin:auto}
.side{position:fixed;top:58px;left:0;bottom:0;width:max-content;min-width:132px;max-width:180px;padding:8px 6px;overflow:auto;background:var(--bg);border-right:1px solid var(--bd);box-shadow:6px 0 24px rgba(0,0,0,.35);z-index:30;transform:translateX(-105%);transition:transform .2s ease;visibility:hidden}
.side.open{transform:none;visibility:visible}
.side .grp{font-size:10px;text-transform:uppercase;letter-spacing:.06em;color:var(--mut);margin:10px 8px 3px}
.nav{display:block;width:100%;text-align:left;white-space:nowrap;background:transparent;border:0;border-radius:7px;padding:6px 10px;font-size:13px;color:var(--fg);cursor:pointer}
.nav:hover{background:var(--btn)}.nav.on{background:var(--btn);box-shadow:inset 3px 0 0 var(--acc);font-weight:600}
.content{min-width:0;padding:12px}
.pg{display:none}.pg.on{display:block}
h2{font-size:18px;margin:2px 0 12px;font-weight:600}
@media(max-width:760px){header #hdr{display:none}}
@media(max-width:480px){header{gap:6px;padding:0 8px}header .right{gap:5px}header .brand{white-space:nowrap;font-size:.95rem}.save{min-width:84px;padding:0 10px}}
.c{background:var(--card);border:1px solid var(--bd);border-radius:10px;padding:14px;margin-bottom:12px}
h3{margin:0 0 10px;font-size:14px;color:var(--mut);font-weight:600}
.row{display:flex;gap:8px;flex-wrap:wrap;align-items:center;margin:6px 0}
button{background:var(--btn);color:var(--fg);border:1px solid var(--bd);border-radius:8px;padding:9px 13px;font-size:14px;cursor:pointer}
button:active{background:var(--acc);color:#fff}button:disabled{opacity:.45}
button.stop{background:#D64545;border-color:#D64545;color:#fff;font-weight:700}
input,select,textarea{background:var(--inp);color:var(--fg);border:1px solid var(--bd);border-radius:6px;padding:7px 8px;font-size:14px}
textarea{width:100%;height:340px;font-family:monospace;font-size:12px}
.mut{color:var(--mut);font-size:13px}.bold{font-weight:700}.okc{color:var(--ok)}.bad{color:var(--red)}
a{color:var(--acc)}
/* Formularios de ajustes: campos en rejilla, los cambiados con el borde de acento */
.fs{display:grid;grid-template-columns:repeat(auto-fill,minmax(190px,1fr));gap:10px 14px}
.f{display:flex;flex-direction:column;gap:4px;font-size:13px;color:var(--mut)}.f input,.f select{width:100%}
.ck{flex-direction:row;align-items:center;gap:8px;color:var(--fg);font-size:14px}.ck input{width:auto}
.chg{border-color:var(--acc)!important;box-shadow:0 0 0 2px rgba(40,181,225,.25)}
p.mut{margin:8px 0 0}
/* Panel: como la pantalla de la placa. Esfera con Az / El en sus esquinas de abajo, GPS y Objetivo a la derecha, 6 botones */
.dash{display:grid;grid-template-columns:minmax(0,1fr) 290px;gap:12px}
.dialc{position:relative;margin:0;padding:8px 8px 60px;display:flex;justify-content:center}
.val{position:absolute;bottom:10px}.val.l{left:14px}.val.r{right:14px;text-align:right}
.val .lab{font-size:13px;color:var(--mut)}.val.t{top:10px;bottom:auto}.vv.s{font-size:26px}.vv.s small{font-size:.5em;color:var(--mut);font-weight:400;margin-left:3px}#hdgv{color:#3ce68a}#hdgbox.old #hdgv{color:var(--mut)}.vv{font-size:34px;font-weight:700;font-variant-numeric:tabular-nums;position:relative;display:inline-block}
.vv sup{position:absolute;left:100%;top:.2em;font-size:.4em;color:var(--mut);font-weight:400}
.rcol{display:flex;flex-direction:column;gap:12px}.rcol .c{margin:0}#gotoc .row button,#ctlc .row button{padding:8px 11px}img.sym{height:17px;vertical-align:-3px}#bcnt td,#bcnt th{padding:3px 9px;text-align:left;white-space:nowrap}h3.fold{margin:0 0 6px;cursor:pointer;display:flex;align-items:center;gap:8px;user-select:none}h3.fold .fsum{flex:1;font-weight:normal;font-size:12px;text-align:right}h3.fold b{font-size:14px;width:14px;text-align:center}.fc.shut h3.fold{margin:0}#ctlBtns{display:grid;grid-template-columns:repeat(3,1fr);gap:6px}#ctlc #ctlBtns button{margin:0;height:40px;padding:3px 4px;font-size:13px;line-height:1.15;display:flex;align-items:center;justify-content:center;gap:5px;white-space:normal;text-align:center;min-width:0}.fc.shut .fb{display:none}.objl{max-height:300px;overflow:auto}.objl table{width:100%;border-collapse:collapse;font-size:12px}.objl td,.objl th{padding:5px 4px;border-bottom:1px solid var(--bd);text-align:left;white-space:nowrap}.objl tr.o{cursor:pointer}.objl tr.o:hover{background:var(--bd)}.objl tr.on{color:var(--ok,#3ce68a);font-weight:bold}.objl td.n{max-width:112px;overflow:hidden;text-overflow:ellipsis}
.b6{grid-column:1/-1;display:grid;grid-template-columns:repeat(6,1fr);gap:8px}
.b6 button{padding:12px 4px;font-size:14px;display:flex;flex-direction:column;align-items:center;gap:4px}.b6 button b{font-size:18px;line-height:1}
.kv{display:grid;grid-template-columns:max-content 1fr;gap:6px 18px;font-size:14px}.kv .k{color:var(--mut)}
@media(max-width:760px){.dash{grid-template-columns:1fr}.b6{grid-template-columns:repeat(3,1fr)}.vv{font-size:26px}}
.sm{display:flex;align-items:center;gap:8px;margin:6px 0}.smc{flex:1}.smb,.sml{display:flex}.smb{align-items:flex-end}.smg{display:flex;gap:2px;align-items:flex-end}.smg i{flex:1;height:10px;border-radius:2px}.smg.p i{height:13px}.smt{width:2px;height:16px;margin:0 3px;border-radius:1px;background:var(--fg);opacity:.8}.sml{font:500 10px/1.2 "Barlow Condensed","Roboto Condensed","Arial Narrow",sans-serif;color:#6F8293;padding-top:1px}.sml .r span{text-align:right}.smv{font:18px "Share Tech Mono",ui-monospace,monospace;color:#4A5D70}
.big{font-size:32px;font-variant-numeric:tabular-nums}
.btn-donate{display:inline-flex;align-items:center;gap:8px;background:#0070e0;color:#fff!important;border-radius:999px;padding:8px 18px;font-weight:600;text-decoration:none;font-size:14px}.btn-donate:hover{background:#003087}
#modal{display:none;position:fixed;inset:0;background:rgba(0,0,0,.55);z-index:60;align-items:center;justify-content:center;padding:16px}
#modal>div{background:var(--card);border:1px solid var(--bd);border-radius:12px;padding:20px;max-width:380px;width:100%;text-align:center}
/* Pantalla dividida: rotor a la izquierda y CAT a la derecha (arriba / abajo en vertical), a la medida de la ventana */
body.split .shell{max-width:none}
body.split .content{display:grid;grid-template-columns:minmax(0,1fr) minmax(0,1fr);gap:12px;height:calc(100vh - 58px);height:calc(100dvh - 58px);overflow:hidden}
body.split .content>.pg.on{display:flex;flex-direction:column;min-height:0;overflow:auto}
body.split #pg-main .dash{flex:1;min-height:0;grid-template-columns:minmax(0,1fr);grid-template-rows:minmax(0,1fr) auto auto}
body.split #pg-main .dialc{min-height:0;overflow:hidden;align-items:center}
body.split .rcol{flex-direction:row;flex-wrap:wrap}body.split .rcol .c{flex:1 1 160px;padding:10px}
body.split #pcat,body.split #ctlc p.mut,body.split #gotoc p.mut,body.split #pg-cat>p.mut{display:none!important}
@media(orientation:landscape){body.split .rcol #ctlc,body.split .rcol #gotoc{flex:1 1 240px}}
body.split #pg-cat>h2{margin-bottom:8px}
@media(orientation:portrait){body.split .content{grid-template-columns:minmax(0,1fr);grid-template-rows:minmax(0,1.2fr) minmax(0,1fr)}body.split #pg-main .dash{grid-template-columns:minmax(0,1fr) minmax(150px,32%);grid-template-rows:minmax(0,1fr) auto}body.split .rcol{flex-direction:column;flex-wrap:nowrap;overflow:auto}body.split .rcol .c{flex:0 0 auto}body.split #ctlc .row,body.split #gotoc .row{margin:3px 0}}
@media(max-width:600px),(max-height:480px) and (orientation:portrait){body.split .content{display:block;height:auto;overflow:visible}body.split .content>.pg.on{overflow:visible}body.split #pg-main .dialc{min-height:280px}}
#toast{position:fixed;left:50%;bottom:18px;transform:translateX(-50%);background:#263443;color:#fff;border-radius:8px;padding:9px 16px;font-size:14px;display:none;z-index:70}
</style><script>
/* Aspecto: se aplica antes de pintar. Automatico = dia / noche por el orto y el ocaso en la posicion de la estacion
   (como sat-aprs y la pantalla); sin posicion todavia, claro de 7 a 19 h local. */
(function(){var M=['sistema','claro','oscuro','rojo','verde','azul'];var P=null;
function md(){var m=null;try{m=localStorage.getItem('rotor-tema')}catch(e){}return M.indexOf(m)>=0?m:'sistema'}
function sunUp(lat,lon,now){var r=Math.PI/180,y=now.getUTCFullYear(),n=(Date.UTC(y,now.getUTCMonth(),now.getUTCDate())-Date.UTC(y,0,0))/864e5,dec=23.44*Math.sin(r*(360/365)*(n+284)),h=now.getUTCHours()+now.getUTCMinutes()/60,H=15*((h+lon/15)-12);return Math.asin(Math.sin(r*lat)*Math.sin(r*dec)+Math.cos(r*lat)*Math.cos(r*dec)*Math.cos(r*H))/r>-0.833}
function autoTheme(){if(P)return sunUp(P[0],P[1],new Date())?'claro':'oscuro';var h=new Date().getHours();return (h>=7&&h<19)?'claro':'oscuro'}
function ap(){var m=md(),t=m==='sistema'?autoTheme():m;document.documentElement.setAttribute('data-tema',t);return t}
window.TEMA={modo:md,poner:function(m){try{localStorage.setItem('rotor-tema',m)}catch(e){}return ap()},pos:function(la,lo){if(la!=null&&lo!=null){P=[la,lo];if(md()==='sistema')ap()}}};
try{ap()}catch(e){}setInterval(function(){if(md()==='sistema')ap()},60000);
})();
</script></head><body>
<svg width="0" height="0" style="position:absolute" aria-hidden="true"><defs>
<filter id="fRojo" color-interpolation-filters="sRGB"><feColorMatrix type="matrix" values="0.36 0.62 0.12 0 0  0 0 0 0 0  0 0 0 0 0  0 0 0 1 0"/></filter>
<filter id="fVerde" color-interpolation-filters="sRGB"><feColorMatrix type="matrix" values="0 0 0 0 0  0.3 0.55 0.1 0 0  0 0 0 0 0  0 0 0 1 0"/></filter>
<filter id="fAzul" color-interpolation-filters="sRGB"><feColorMatrix type="matrix" values="0 0 0 0 0  0.15 0.28 0.05 0 0  0.42 0.78 0.15 0 0  0 0 0 1 0"/></filter>
</defs></svg>
<header><img class="logo" src="data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAAGAAAABgCAMAAADVRocKAAAAwFBMVEVap5tHstYqZmdh2qc2pZlg1eGK37cjbJJHkXc6nnWg6tAcJS4ZKU8gLTc92KYiQz5JfG4/sNgcJS4dMzocJS4dN0YcRUMgOUMiR0gkV1EmZVkbR2pr6akviLFS6KNy9LQcVk432JUcVXgrdJMkaIoxeGY2hmxL5JwgND2U+MQcZVZWp4lK25qG9rseZIgcJS42lbtP2ahv2qis+NE1mcU6pMwcJS5Pt40XQj1NyJEcJS4cJS5HlnpoxpswyZBSyes+MFLPAAAAQHRSTlP//////////////17////////+/wH//////////////////////////////////83///////8x////bLr/////1JGC+AAABxVJREFUeNq9mol2okgUhovNJd2dmSmGpQirCmhQowSDJmre/63mrwLtdJ+Ogt3MPTkGSPw/7lK3gIL8+9FeXt+e6G/Z09vryw+S5MP262+KnyGvvwT8KfmfEGfAG/2j9vYT4IX+cXv5COhA/0QgnenXBAGgHdkJ8NYV4K0CfKGd2RcBeOoO8MQBHTrAXSBdOsBdIC+0U3shr90CXkmzGtV/aU0qlTw10jVMYXZt1V4T0hNppF9pC9Xt1jzvGQ0IpJF8pc2c+O8B7G/HCc2tOLq9iiBX9bnQ1nQI6d3dPdd21yPEMbc/BKot4KwPeQbx5+dZr+fW1lvMnp97NcO4iLgC4EGPyd1s4Squu5jNxPnPsIt97CoJR9wEOOnrDnmeuakbLGZ3PYVUpnCHFvzoLI95CC8QyKX4mLqdzRZ+6s5mPTKIH79bPEDUAE6DBXH0kxNtAVs9zoM08hc9kjiPDrdKnm+Fj3HWEwh3sL1AIJ/qG/o2C/xoHriZEwptOU5IlmVkn8SP/EjoZL2FP/eD0tTN9gDdPgTzyA8gz5wwjDNEflZbT8kSTgXCdaMoOLBPCeRz/VzBV/M4ZCx09gpKJ6iLFAUVAJLFHCEfQFByprcF2Gsf+iQMWcj2+SLwUz9AKXEDyecV1OPOsXDvwtE1awn4a+4fo2BvQj/JUZG8UFGmGa/S7JD3ZgFn5AkIZgJCOv+E8BlgB30/0W2TlQt3jmrMEfWqgPhnkuW9IIVTJQNBdqOjv7PbePDX/D4KhH6VaWUvKomF3ES9OsnB9aM0yOUQBL92oXmI7F0wNJjJeKb9XMiHTB7wMs32scMYYImC2ChubLJt7O5YyyRvHbQABycZ+SXkGYsRlUXAbbHIy4Tx2s14fl2Z/6fdPMnf+zRToO/uTZRKfIC4j1KqLAgOon6r/OJcDGPadhygUwyUY+Qm0Gd7V6QU5vIPP00Vt3TgROwjvyVmOKv1QIOxne8OTGY7O96SAveQDeI4TvZlHoj8xryC/HQuG5/qfwqY2pjo9e1guGW27IpMD+TQNHndmxjZuYg+vDOTkum2NW3Vi4Cw0FsM3uhRqS5veSWE2dlCp3TTKPVlMV2fAqS3bNdTS1yn7NLjHJk2GSFiH/UTxw7ym0bR3BGXMVZbQE0whF6J+CemGWuapIsDIXl+zh5DPrp2js3Pv45Qa4BlW8w2zHie4ONO00gNOCwW5NExY3/ATBs/JwduAOhEYwYU+IZUecDYIwAHdCWMZsRNMS7pX5z0p5Zha9r7mEdeV88A5/HAxxnvF/b4/V1zDMu47apiatFY20ga4R6MNekdADPLlRyTTuAqShkS7X2j7Q2M40+vvC6HiBJts5EkBIGO3zcCsFPqboEMm9q7JGkl/twWMNWBmBoWLbViIxFdAAps1ID1Gh9pqRMOUEzhgN7+0hHfU6SikMaUA6QVJ9lOMhzOo2g3TBJHh1sbKa8idMOlo2FY602x+gDABhpFqB6PwxB9Q5ffN8XGZbd6wGd+dbWSJhXA+2eFDV6nqqoOUUI2AEWhrm8HwAPV8yoPJhtv42EDBLO8Xw9F7cKt1Wpt3wQQMdI5QOjSSdEvBAAEB/HnDYKqkuepAFg3AlBFAKwka8oB4xUAUxjOGJXJD642AOyMmz2waKL0ESOZWlT2Jp7HK174YPPf1JJWnqdk1LoRMLV0tvaqGAGwXHrFaoUfbt5qrPO8eP11TK1bbqHqgbBT4cLGpgCM+svJZMxtMllOCri18fp9b32pUVzxQMRo3B97HvbH/eXJ+iOuT70CLJLpIkJW65vAKSYRCyPBg0oxptQA57tNKALEvVk73FG0lttuY1GJ90uEpIDgN+uDIWab8WS8VEs4cFuI6ixgMCP0y8Kz6Lfpt2/nv40LcCdjPowN/XYAXIjXiPoEFTQRYa4YsrfCwUlfGVLjogP02rMKfFtVRzjXEYbBWOaxsWwZm+KYOjev6F/zwEK7sNdQ6/dHo2W/znB/Mhr1cUTGGPhNQDWc70eQrwxj4bz9oA7rDN8IqG9nLf2oPozOqg/f9REg64oDDQA4SdsH4eFHGz3IvlPPxjcD6knBos79z/qwdUKvnv81gBjP6M00Of4sb5QqvX7+VwHchyn3QVWNH/XVnW5czXADQJ1oA4n+SDASkeAGjx6vAkRXhZYdJcaDUdmDIadMNNHp1UebjQCcoLMo/loDoO/QJvFpBDiXEovkivDVnsv00gVvW4DFnUApORH7Wuk3KtDGgNMNlVERvtq7hNYXi/qfAQBRDQgagyD0Gz+7bgioxgPyIEfx8aTf7IstAHACmT7GrfRbAYSsTps/2xeA5isseu1HC3X+eL/FIlrbxYlqgaLzJZbOF4k6X+bqfqGu86XG7hdLO1/u7X7Buvsl985fGuj+tYfuX9z4H1496f7lmY5e//kPJSDz296URR4AAAAASUVORK5CYII=" alt="APRS LoRa+" width="38" height="38"><span class="brand"><span>APRS LoRa+</span><small class="brand-sub">Rotor <span id="ver"></span></small></span>
<div class="right"><span id="hdr"></span>
<button class="hb ic" id="fsBtn" type="button" title="Pantalla completa" aria-label="Pantalla completa"><svg xmlns="http://www.w3.org/2000/svg" width="16" height="16" fill="currentColor" viewBox="0 0 16 16" aria-hidden="true"><path id="fsIco" d="M1.5 1a.5.5 0 0 0-.5.5v4a.5.5 0 0 1-1 0v-4A1.5 1.5 0 0 1 1.5 0h4a.5.5 0 0 1 0 1zM10 .5a.5.5 0 0 1 .5-.5h4A1.5 1.5 0 0 1 16 1.5v4a.5.5 0 0 1-1 0v-4a.5.5 0 0 0-.5-.5h-4a.5.5 0 0 1-.5-.5M.5 10a.5.5 0 0 1 .5.5v4a.5.5 0 0 0 .5.5h4a.5.5 0 0 1 0 1h-4A1.5 1.5 0 0 1 0 14.5v-4a.5.5 0 0 1 .5-.5m15 0a.5.5 0 0 1 .5.5v4a1.5 1.5 0 0 1-1.5 1.5h-4a.5.5 0 0 1 0-1h4a.5.5 0 0 0 .5-.5v-4a.5.5 0 0 1 .5-.5"/></svg></button>
<button class="hb ic" id="cfgBtn" type="button" title="Configuración" aria-label="Configuración" aria-expanded="false"><svg xmlns="http://www.w3.org/2000/svg" width="16" height="16" fill="currentColor" viewBox="0 0 16 16" aria-hidden="true"><path d="M8 4.754a3.246 3.246 0 1 0 0 6.492 3.246 3.246 0 0 0 0-6.492M5.754 8a2.246 2.246 0 1 1 4.492 0 2.246 2.246 0 0 1-4.492 0"/><path d="M9.796 1.343c-.527-1.79-3.065-1.79-3.592 0l-.094.319a.873.873 0 0 1-1.255.52l-.292-.16c-1.64-.892-3.433.902-2.54 2.541l.159.292a.873.873 0 0 1-.52 1.255l-.319.094c-1.79.527-1.79 3.065 0 3.592l.319.094a.873.873 0 0 1 .52 1.255l-.16.292c-.892 1.64.901 3.434 2.541 2.54l.292-.159a.873.873 0 0 1 1.255.52l.094.319c.527 1.79 3.065 1.79 3.592 0l.094-.319a.873.873 0 0 1 1.255-.52l.292.16c1.64.893 3.434-.902 2.54-2.541l-.159-.292a.873.873 0 0 1 .52-1.255l.319-.094c1.79-.527 1.79-3.065 0-3.592l-.319-.094a.873.873 0 0 1-.52-1.255l.16-.292c.893-1.64-.902-3.433-2.541-2.54l-.292.159a.873.873 0 0 1-1.255-.52zm-2.633.283c.246-.835 1.428-.835 1.674 0l.094.319a1.873 1.873 0 0 0 2.693 1.115l.291-.16c.764-.415 1.6.42 1.184 1.185l-.159.292a1.873 1.873 0 0 0 1.116 2.692l.318.094c.835.246.835 1.428 0 1.674l-.319.094a1.873 1.873 0 0 0-1.115 2.693l.16.291c.415.764-.42 1.6-1.185 1.184l-.291-.159a1.873 1.873 0 0 0-2.693 1.116l-.094.318c-.246.835-1.428.835-1.674 0l-.094-.319a1.873 1.873 0 0 0-2.692-1.115l-.292.16c-.764.415-1.6-.42-1.184-1.185l.159-.291A1.873 1.873 0 0 0 1.945 8.93l-.319-.094c-.835-.246-.835-1.428 0-1.674l.319-.094A1.873 1.873 0 0 0 3.06 4.377l-.16-.292c-.415-.764.42-1.6 1.185-1.184l.292.159a1.873 1.873 0 0 0 2.692-1.115z"/></svg></button>
<div class="thm"><button class="hb ic" id="themeBtn" type="button" title="Aspecto" aria-label="Aspecto"></button><div class="menu" id="themeMenu"><button type="button" data-t="sistema">Automático</button><button type="button" data-t="claro">Claro</button><button type="button" data-t="oscuro">Oscuro</button><hr><button type="button" data-t="rojo">Nocturno (rojo)</button><button type="button" data-t="verde">Táctico (verde)</button><button type="button" data-t="azul">Táctico (azul)</button></div></div>
<button class="save" id="saveBtn" type="button" onclick="saveAll()" title="Guardar los ajustes cambiados y reiniciar">Guardar</button></div></header>
<div class="shell">
<aside class="side" id="side">
<div class="grp">Mando</div>
<button class="nav" data-pg="main">Panel</button>
<button class="nav" data-pg="split" data-need="cat">Rotor + CAT</button>
<button class="nav" data-pg="cat" data-need="cat">Radio (CAT)</button>
<button class="nav" data-pg="mem" data-need="cat">Memorias</button>
<button class="nav" data-pg="ant" data-need="ant">Antena</button>
<div class="grp">Ajustes</div>
<button class="nav" data-pg="set">Ajustes</button>
<button class="nav" data-pg="sta">Estación</button>
<button class="nav" data-pg="con">Conectividad</button>
<button class="nav" data-pg="rot">Rotor</button>
<button class="nav" data-pg="dir" data-plat="esp">Control directo</button>
<button class="nav" data-pg="mot" data-plat="pi">Motores</button>
<button class="nav" data-pg="cal" data-need="cal">Calibración</button>
<button class="nav" data-pg="rig">Emisora (CAT)</button>
<button class="nav" data-pg="sky" data-plat="pi">Cielo y satélites</button>
<button class="nav" data-pg="gps">GPS</button>
<button class="nav" data-pg="lan">Red local</button>
<button class="nav" data-pg="wind">Viento</button>
<button class="nav" data-pg="sens">Sensores</button>
<button class="nav" data-pg="sd" data-need="sd">microSD</button>
<button class="nav" data-pg="adv">Avanzado</button>
<div class="grp">Información</div>
<button class="nav" data-pg="info">Información</button>
<button class="nav" data-pg="about">Acerca de</button>
</aside>
<main class="content">

<section class="pg" id="pg-main">
<div class="c" id="updBn" style="display:none;border-color:var(--ac,#28B5E1)"><span id="updBnT"></span> <a href="#" onclick="show('about');return false">Ver en Acerca de</a></div>
<div class="dash">
<div class="c dialc" id="dialc"><canvas id="cmp" width="300" height="300"></canvas>
<div class="val l t" id="hdgbox" style="display:none"><div class="lab">Rumbo</div><div class="vv s"><span id="hdgv">--</span><sup>°</sup></div></div>
<div class="val r t" id="sogbox" style="display:none"><div class="lab">Velocidad</div><div class="vv s"><span id="sogv">--</span><small id="sogu">kn</small></div></div>
<div class="val l"><div class="lab">Az</div><div class="vv"><span id="az">--</span><sup>°</sup></div></div>
<div class="val r" id="elbox"><div class="lab">El</div><div class="vv"><span id="el">--</span><sup>°</sup></div></div></div>
<div class="rcol">
<div class="c" id="gpsc" style="display:none"><div class="row" style="justify-content:space-between;margin:0 0 6px"><h3 style="margin:0">GPS</h3><span id="gstat" class="mut"></span></div>
<div id="gpos" style="font-size:19px;font-variant-numeric:tabular-nums">—</div><div class="mut" id="gmeta" style="margin-top:4px"></div></div>
<div class="c"><div class="row" style="justify-content:space-between;margin:0 0 6px"><h3 style="margin:0">Objetivo</h3><span id="trkName" style="color:var(--acc)">--</span></div>
<div class="row" style="justify-content:space-around;margin:4px 0"><div style="text-align:center"><div class="mut">Az</div><div style="font-size:22px;font-variant-numeric:tabular-nums"><span id="trkAz">--</span>°</div></div><div style="text-align:center"><div class="mut">El</div><div style="font-size:22px;font-variant-numeric:tabular-nums"><span id="trkEl">--</span>°</div></div></div>
<div class="mut" id="trkInfo"></div></div>
<div class="c"><div id="st" style="color:var(--acc)">—</div><div class="mut" id="aprs"></div><div class="mut" id="hdgInfo"></div><div class="mut" id="gyInfo"></div><div class="mut" id="attInfo"></div></div>
<div class="c fc" id="gotoc"><h3 class="fold" onclick="fold('gotoc')" title="Desplegar / recoger"><span>Ir a</span><span class="mut fsum"></span><b class="farr">▾</b></h3><div class="fb"><div class="row" style="margin:0"><input id="gaz" type="number" step="0.1" placeholder="AZ" style="width:76px"><input id="gel" type="number" step="0.1" placeholder="EL" style="width:76px" class="elb"><button onclick="go()">Ir</button><button onclick="cmd({c:'clear'})">Borrar fallo</button></div>
<p class="mut">Mantén pulsado CCW / CW / UP / DOWN para mover a mano.</p></div></div>
<div class="c fc" id="ctlc"><h3 class="fold" onclick="fold('ctlc')" title="Desplegar / recoger"><span>Seguir</span><span class="mut fsum" id="ctlSum"></span><b class="farr">▾</b></h3><div class="fb" id="ctlb">
<div class="row" id="ctlBtns" style="margin:0"><button onclick="cmd({c:'track',t:'sun'})">☀ Sol</button><button onclick="cmd({c:'track',t:'moon'})">☾ Luna</button><button data-plat="pi" onclick="satPick()">🛰 SAT</button><button data-plat="pi" onclick="h1Toggle()">📡 H1</button><button onclick="habToggle()" title="Globo estratosférico por sus balizas APRS"><img class="sym" alt="" src="data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAACEAAAArCAYAAAD2f+EJAAADVUlEQVR42s2Yz0/TYBjHPx0zTkmxwYNANJREl7iLRQhXajTxZII340U8edKgXoyX0ZsHEuUvGCcT9QD44+BpW+LFRaRcPEwDNRK4aGhCNBNDXg9tRze6ydpB/SZPmr7rnufb933zfb5vJSJAgO67tSSwwuSRWiioAWPAKLXF62EBJlAE5sIS8xdWBUwKWBEgQkZeNCfdlMBkhMKNyKh7Wg73wVmc6a/CRsYk7ZvzPr7SG/gC5yijsAmAyjoqaztp4K4EMw1JCNA26MovcUYpMoRJGhuZAkNEhcImGmVU1vlJ6uYLHswEkPignObb4hdOqc2S1b1ZNbkfHun62avDIAyb9SRywDiAzkK12CgLeGNRUGAIG5kl0pikeYdmfufSYM0+mOC+mEUXbd6M/4pxP4nHB1zci8Xqcrg3GvFgwCMhAn9Op0DugDOHnavc4Yx58MaDsP7HCQ/lCqxtweffsPDT/+RVydWFFQBGZSfSqdpi+4HiphOvbUMSoDMq57nXA72H4lgOI0kpQ8wwnT1RyogYSQwmfJoeC6SRT2aiKmjxYA7AIzEfE4l5P4m5GJbE9mYi6a6LLUqZaSDb8C8ffznXta1aEdoLPNE7f9Q/Oi2NfLJruqgoZRQc+VZZ/7MjJmGK/ovQnRM2I50DHolaV1XK6OJa90E0romD9pa7vOaeLL/7oN7Y0/dhuf6yGGD9mhgh2+2a9l5IKG5TUwoM4flNi75mdi0QGmVu8IoxiqisXZACNKnh4ec5l7RbPMxv0KW0q1HB8GSIE9iHcSDn3Y1RQKNctfSaz9oHeUqTNNNcx6J3BoZvhqZ/kjePc1wRG8ihLZy7vEQ9DuZCElhpCwEfkdkWCWyIdvtWAYo7tfEQCCKyCCJfFysuiR/d3RP72vryuq6OqapwOO2OW5cvi2w2q+/LRxIP2Wy2KmSWtfP9I5VK0dPTA1AwDONCKzkTLSuOYdjAVQBVVavhEgBoWQ86Qh0ZikVL13UpoL88MQzjWav5EqE12DAmgcLy8jKrq6tsb2/bjjS3jo4om7S/v3/J2Q6p+Uql8nZqaqqwr1/vgvB+9nZOlo/qRw4n7MqWUM5efDQQJk8yComuzqR6/FhSBeiMcHRN8B8g0kw8fbl0lzY0qL/lHJ+P7ChBHgAAAABJRU5ErkJggg=="> HAB</button><button data-need="obj" onclick="objOpen('aprs')" title="Estación APRS de la lista (radio y aprs.fi)">APRS</button><button data-need="obj" onclick="objOpen('ais')" title="Barco de la lista del receptor AIS">AIS</button><button data-need="obj" onclick="objOpen('adsb')" title="Avión de la lista del receptor ADS-B">ADS-B</button><button onclick="cmd({c:'track',t:'off'})">Dejar de seguir</button></div>
<div id="habp" style="display:none;border-top:1px solid var(--bd);padding-top:8px;margin-top:8px"><div class="row"><input id="habCall" placeholder="Indicativo (vacío = el que se oiga)" style="flex:1;min-width:150px"><button onclick="habGo()">Seguir globo</button></div>
<p class="mut">Sigue al globo por sus balizas APRS (las que oye la caja o le manda la app), con su altura y la estimación entre balizas. Con <b>hab.auto</b>, al oír un globo el rotor lo sigue solo si está libre (Estación > Globos).</p></div>
<div id="objp" style="display:none;border-top:1px solid var(--bd);padding-top:8px;margin-top:8px"><div class="row" style="margin:0 0 6px"><b id="objT" style="flex:1"></b><button onclick="objLoad()">↻</button><button onclick="objClose()">×</button></div>
<div class="row" id="objFi" style="display:none;margin:0 0 6px"><input id="objQ" placeholder="Indicativos en aprs.fi (EA7JRS-9, EB1ABC…)" style="flex:1;min-width:150px"><button onclick="objFind()">Buscar en aprs.fi</button></div>
<div id="objL" class="objl"></div><p class="mut" id="objN"></p></div>
<div id="h1p" style="display:none;border-top:1px solid var(--bd);padding-top:8px;margin-top:8px">
<div class="row"><label class="mut">Fuente <select id="h1pre" onchange="h1Pre()"><option value="">— elige o escribe —</option><option value="g0,0">Centro galáctico (l0 b0)</option><option value="g90,0">Cygnus, plano galáctico (l90 b0)</option><option value="g140,0">Perseo, plano (l140 b0)</option><option value="g180,0">Anticentro (l180 b0)</option><option value="r350.85,58.815">Casiopea A</option><option value="r299.868,40.734">Cygnus A</option></select></label></div>
<div class="row"><label class="mut">RA ° <input id="h1ra" type="number" step="0.01" style="width:90px"></label><label class="mut">Dec ° <input id="h1dec" type="number" step="0.01" style="width:90px"></label><label class="mut">gal l ° <input id="h1l" type="number" step="0.1" style="width:80px"></label><label class="mut">gal b ° <input id="h1b" type="number" step="0.1" style="width:80px"></label></div>
<div class="row"><button onclick="h1Track()">Seguir (sidéreo)</button><button onclick="drRun(true)">Barrido por deriva</button><button onclick="drRun(false)">Parar</button><span class="mut" id="drOut"></span></div>
<p class="mut">Línea de hidrógeno (1420 MHz, solo recepción): sigue un punto fijo del cielo (RA/Dec J2000 o galácticas l/b) con el giro sidéreo. El barrido por deriva recorre declinaciones en el meridiano (ajustes <code>drift</code>) y lo registra en un CSV.</p></div>
</div>
</div></div>
<div class="b6">
<button data-m="ccw"><b>◀</b>CCW</button><button class="stop" onclick="cmd({c:'stop'})"><b>■</b>STOP</button><button data-m="cw"><b>▶</b>CW</button>
<button data-m="down" class="elb"><b>▼</b>DOWN</button><button onclick="cmd({c:'park'})"><b>◉</b>PARK</button><button data-m="up" class="elb"><b>▲</b>UP</button></div>
</div>
<div class="c" id="pcat" style="display:none;margin-top:12px"><div class="row" style="justify-content:space-between"><h3 style="margin:0">Radio (CAT) <span class="mut" id="pcrig"></span></h3><button onclick="show('cat')">Abrir</button></div>
<div class="row"><span class="big" id="pcf">---.---.---</span><span class="mut">MHz</span><span id="pcm"></span><span id="pcp"></span></div>
<div class="sm"><div class="smc"><div class="smb"><div class="smg" id="smA2" style="flex:9"></div><div class="smt"></div><div class="smg p" id="smB2" style="flex:6"></div></div></div><span class="smv" id="csm2">S—</span></div>
<div class="row"><button onclick="catT(-1)">−</button><button onclick="catT(1)">+</button><span class="mut" id="pcstep"></span><span id="pcmodes" class="row" style="margin:0"></span></div></div>
</section>

<section class="pg" id="pg-cat"><h2>Radio (CAT) <span class="mut" id="crig"></span></h2>
<div class="c"><div class="row"><span class="big" id="cf">---.---.---</span><span class="mut">MHz</span><span id="cm"></span><span id="cp"></span><span id="cl"></span></div>
<div class="sm"><div class="smc"><div class="smb"><div class="smg" id="smA" style="flex:9"></div><div class="smt"></div><div class="smg p" id="smB" style="flex:6"></div></div>
<div class="sml"><div style="flex:9;display:flex"><span style="flex:2">1</span><span style="flex:2">3</span><span style="flex:2">5</span><span style="flex:2">7</span><span style="flex:1;color:#FF9A2E">9</span></div><div style="width:8px"></div><div class="r" style="flex:6;display:flex"><span style="flex:1">+20</span><span style="flex:1">+40</span><span style="flex:1">+60</span></div></div></div>
<span class="smv" id="csm">S—</span></div>
<div class="row mut"><span id="ctx"></span><span id="ctn"></span><span id="ctr"></span></div>
<div class="row"><input id="cfi" type="number" step="0.000001" placeholder="MHz" style="width:140px"><button onclick="catF()">Sintonizar</button><button onclick="catT(-1)">−</button><select id="cst"><option value="10">10 Hz</option><option value="100">100 Hz</option><option value="1000" selected>1 kHz</option><option value="5000">5 kHz</option><option value="12500">12,5 kHz</option><option value="25000">25 kHz</option><option value="100000">100 kHz</option></select><button onclick="catT(1)">+</button></div>
<div class="row" id="cmodes"></div>
<div class="row"><button id="cvfo" onclick="cmd({c:'catset',vfo:'swap'})">A / B</button><button id="ctrk" onclick="catTrk()">Seguir satélite</button><button id="cptt" class="stop">PTT</button></div><div class="row" id="caur" style="display:none"><button id="caub" onclick="auToggle()">Escuchar</button><label>Volumen <input id="cauv" type="range" min="0" max="100" value="60" style="width:120px" oninput="if(auGain)auGain.gain.value=this.value/100"></label><span class="mut" id="caus"></span></div></div>
<div class="c" id="decc" style="display:none"><div class="row"><b>Descodificador</b><button id="decb" onclick="decToggle()">Encender</button>
<select id="decm" onchange="decSet({mode:this.value})"><option value="cw">CW</option><option value="rtty">RTTY 45 / 170</option><option value="psk31">BPSK31</option><option value="psk63">BPSK63</option></select>
<button id="decr" style="display:none" onclick="decSet({rev:!decSt.rev})">Invertir</button><button onclick="if(decSt.pk)decSet({hz:decSt.pk})" title="Pone el tono en la señal más fuerte">Al pico</button><button onclick="decSet({clear:true});$('dect').textContent=''">Borrar</button><span class="mut" id="decs"></span></div>
<canvas id="decw" width="512" height="96" style="width:100%;max-width:768px;height:96px;background:#0d1219;border-radius:8px;cursor:crosshair;display:block" onclick="decClick(event)" title="Toca la señal para poner ahí el tono"></canvas>
<pre id="dect" style="margin:8px 0 0;min-height:4.5em;max-height:14em;overflow:auto;white-space:pre-wrap;word-break:break-word;font-family:ui-monospace,Menlo,Consolas,monospace;font-size:15px;line-height:1.4"></pre>
<p class="mut">Texto de lo que se recibe en CW, RTTY o PSK, sacado del sonido del receptor. La cascada va de 0 a 3 kHz: toca la señal para poner ahí el tono. Solo recibe.</p></div>
<div class="c" id="bcnc" style="display:none"><div class="row"><b>Balizas</b><button id="bcnb" onclick="bcnSet({on:!bcnSt.on})">Encender</button>
<select id="bcnm" onchange="bcnSet({mode:this.value})"><option value="ft8">FT8</option><option value="ft4">FT4</option><option value="wspr">WSPR</option><option value="fst4w120">FST4W-120</option><option value="fst4w300">FST4W-300</option></select>
<button onclick="bcnRows=[];bcnSet({clear:true})">Borrar</button><span class="mut" id="bcns"></span></div>
<div id="bcnt" style="max-height:22em;overflow:auto;margin-top:8px"></div>
<p class="mut">FT8, FT4, WSPR y FST4W del sonido del receptor, ranura a ranura, y las balizas de telegrafía que se identifican con «DE» (con el descodificador en CW). El receptor ha de estar en USB, con el dial en la frecuencia de la banda, y este equipo con la hora bien puesta. Con locator, la distancia y el rumbo desde la estación; <i>Apuntar</i> lleva ahí el rotor. Solo recibe.</p></div>
<div class="c" id="cx" style="display:none"><h3>Mandos de la emisora</h3><div class="fs" id="cxl"></div><div class="row" id="cxf" style="margin-top:10px"></div><div class="fs" id="cxo" style="margin-top:6px"></div>
<div id="cxm" style="margin-top:10px"></div><p class="mut">Los que tiene la emisora (por Hamlib, CI-V de Icom, Yaesu o Kenwood / Elecraft): solo salen los que contesta. Se cambian al momento.</p></div>
<div class="c" id="cact" style="display:none"><h3>Funciones de la emisora</h3><div id="cactb"></div><p class="mut" id="cactn"></p></div>
<div class="c"><h3>Bandas</h3><div class="row" id="cbands"></div><p class="mut">Cada banda recuerda su última frecuencia y modo.</p></div>
<p class="mut">El PTT solo emite mientras se mantiene pulsado y si está permitido (<code>cat.ptt</code>). El Doppler lo da la app o el tracker (<code>cattrack</code>); GPredict puede usar rigctld.</p>
</section>

<section class="pg" id="pg-mem"><h2>Memorias</h2>
<div class="c"><div id="cmem" class="mut">—</div>
<div class="row"><input id="cmn" maxlength="16" placeholder="Nombre"><button onclick="memOp({op:'save',n:$('cmn').value})">Guardar lo actual</button></div></div>
<div class="c"><h3>Split, tono y filtro</h3>
<div class="row"><button id="csplit" onclick="cmd({c:'catset',split:!(cat&&cat.sp)})">Split</button><input id="ctone" type="number" step="0.1" min="0" max="254.1" placeholder="CTCSS Hz (0 = no)" style="width:150px"><button onclick="cmd({c:'catset',tone:+$('ctone').value||0})">Tono</button>
<span id="cbwr" style="display:none"><span class="mut">Filtro </span><select id="cbw" onchange="cmd({c:'catset',bw:+this.value})"></select></span></div>
<div class="row" id="cantr" style="display:none"><span class="mut">Antena </span><span id="cants"></span></div>
<div class="row" id="clnar" style="display:none"><span class="mut">Ganancia RF (paso) </span><button onclick="cmd({c:'catset',lna:cat.lna-1})">−</button><b id="clna"></b><button onclick="cmd({c:'catset',lna:cat.lna+1})">+</button><span class="mut" id="clnat"></span></div>
<div class="row" id="cprofr" style="display:none"><input id="cprof" maxlength="60" placeholder="Perfil de SDRconnect (Bias-T…)" style="width:230px"><button onclick="if($('cprof').value.trim())cmd({c:'catset',prof:$('cprof').value.trim()})">Aplicar perfil</button><span class="mut" id="crun"></span></div></div>
</section>

<section class="pg" id="pg-ant"><h2>Antena</h2>
<div class="c" data-need="cat"><div class="row" style="align-items:flex-start"><canvas id="swc" width="260" height="260" style="max-width:260px;background:#0d1219;border-radius:10px"></canvas>
<div style="flex:1;min-width:200px"><div class="mut" id="swst">Barrido: el S-meter en cada punto del giro</div>
<div class="row"><label class="mut">Desde ° <input id="swf" type="number" value="0" style="width:64px"></label><label class="mut">Hasta ° <input id="swt" type="number" value="355" style="width:64px"></label><label class="mut">Paso ° <input id="sws" type="number" value="5" style="width:52px"></label></div>
<div class="row"><button onclick="swRun(1)">Barrido 360°</button><button onclick="cmd({c:'peak',on:true,span:10,step:2})">Auto-pico ±10°</button><button class="stop" onclick="swRun(0)">Parar</button></div>
<div class="row"><button id="swgo" onclick="swGo()" disabled>Apuntar al máximo</button><a id="swcsv" class="mut" href="/sd" style="display:none">CSV en la microSD</a></div>
<h3 style="margin-top:14px">Balizas IBP</h3><div class="mut" id="ibpst"></div>
<div class="row"><button onclick="cmd({c:'track',t:'ibp'})">IBP corto</button><button onclick="cmd({c:'track',t:'ibp',lp:true})">IBP largo</button><button onclick="cmd({c:'track',t:'off'})">Parar</button></div></div></div>
<p class="mut">El barrido gira la antena y lee el S-meter en cada punto; el auto-pico afina ±10° alrededor de donde apunta. IBP: con la emisora en 14.100, 18.110, 21.150, 24.930 o 28.200, el rotor apunta a la baliza del NCDXF que está emitiendo.</p></div>
<div data-plat="pi">
<div class="c"><h3>Perfil de antena</h3><div class="row"><select id="selAnt" style="min-width:220px" onchange="antApply(this.value)"></select></div>
<p class="mut">Perfil mecánico (ejes, reducciones, topes): FB250+ u otro archivo. Solo con motores paso a paso. Cambiar reinicia el equipo.</p><div class="mut" id="hatInfo" style="display:none;margin-top:8px"></div></div>
<div class="c"><h3>Calibrar ganancia (dos puntos)</h3>
<div class="row"><select id="calAx"><option value="az">Acimut</option><option value="el">Elevación</option><option value="x">Inclinación</option></select><button onclick="calMark()">Marcar punto A</button><input id="calDeg" type="number" step="0.1" placeholder="grados A→B" style="width:120px"><button onclick="calGain(false)">Calcular</button></div>
<div class="row mut" id="calOut"></div><p class="mut">Marca A en una referencia, mueve a mano a otra conocida, escribe los grados girados y «Calcular»: propone la reducción <code>gear</code> real; «Aplicar» la guarda y reinicia.</p></div>
<div class="c"><h3>Calibrar con Inmarsat</h3><div class="row"><label class="mut">Longitud sat. <input id="inmLon" type="number" step="0.1" style="width:90px"></label><button onclick="inmPoint(false)">Apuntar</button><button onclick="inmPoint(true)">Fijar aquí</button></div>
<div class="row mut" id="inmOut"></div><p class="mut">Apunta al geoestacionario con la posición del GPS; afina al máximo de su baliza y «Fijar aquí» corrige el cero. 25 = I-4 F2 (EMEA).</p></div>
<div class="c"><h3>Modelo de apuntado</h3><div class="row"><select id="ptRef"><option value="sun">Sol</option><option value="moon">Luna</option><option value="inmarsat">Inmarsat</option></select><button onclick="ptAdd()">Añadir referencia</button><button onclick="ptFit()">Ajustar</button><button onclick="ptClear()">Borrar referencias</button></div>
<div class="row"><label class="mut ck f"><input type="checkbox" id="ptOn" onchange="ptEnable(this.checked)"> Aplicar el modelo</label><button onclick="pkRun(true)">Auto-pico (SDR)</button><button onclick="pkRun(false)">Parar</button></div>
<div class="row mut" id="ptOut"></div><p class="mut">Centra a mano 3 o más referencias conocidas y «Ajustar» corrige el desalineado del montaje. Con una sonda del SDR (<code>peak</code>), «Auto-pico» afina solo.</p></div>
<div class="c"><h3>StallGuard (TMC2209)</h3><div class="row"><button onclick="sgRead()">Leer</button><span class="mut" id="sgOut"></span></div><p class="mut">Para afinar el umbral <code>sgthrs</code> del homing sensorless.</p></div>
</div>
</section>

<section class="pg" id="pg-set"><h2>Ajustes</h2>
<div class="c" id="lcdc" style="display:none"><h3>Pantalla <span class="mut">· se aplica al momento</span></h3><div class="fs">
<label class="f">Brillo <span class="row" style="margin:0"><input id="lcB" type="range" min="10" max="100" step="10" style="flex:1"><span id="lcBv" style="min-width:42px;color:var(--fg)"></span></span></label>
<label class="f">Atenuar sin tocar <select id="lcD"><option value="0">Nunca</option><option value="60">1 min</option><option value="300">5 min</option><option value="900">15 min</option></select></label>
<label class="f">Tema <select id="lcM"><option value="0">Automático (día / noche)</option><option value="1">Claro</option><option value="2">Oscuro</option></select></label></div></div>
<div class="c"><h3>Reiniciar</h3><div class="row"><button class="stop" onclick="if(confirm('¿Reiniciar el equipo?')){cmd({c:'reboot'});modal('Reiniciando…');waitBack()}">Reiniciar el equipo</button></div></div>
</section>

<section class="pg" id="pg-sta"><h2>Estación</h2>
<div class="c"><div class="fs">
<label class="f">Nombre <input data-k="name" maxlength="24"></label>
<label class="f">Indicativo <input data-k="aprs.call" data-t="u" maxlength="9" style="text-transform:uppercase"></label>
<label class="f">Latitud <input data-k="aprs.lat" type="number" step="0.00001"></label>
<label class="f">Longitud <input data-k="aprs.lon" type="number" step="0.00001"></label>
<label class="f">PIN (app y WebUI) <input data-k="pin" type="password" data-t="pw" placeholder="(sin cambios)" autocomplete="new-password"></label>
<label class="f">Comentario de la baliza <input data-k="aprs.comment" maxlength="40"></label>
<label class="f" data-plat="esp">LED de estado (GPIO, -1 = no) <input data-k="led" type="number"></label></div>
<p class="mut">Indicativo APRS y coordenadas fijas (para sol, luna, satélites y la baliza) cuando no hay GPS; con GPS manda el GPS. El PIN protege la app y la WebUI.</p></div>
<div class="c"><h3>Mando por APRS</h3><div class="fs">
<label class="f ck" data-plat="pi"><input type="checkbox" data-k="aprs.enabled"> APRS por un TNC KISS</label><label class="f" data-plat="pi">KISS <input data-k="aprs.kiss"></label>
<label class="f">Destino (tocall) <input data-k="aprs.tocall"></label><label class="f">Ruta <input data-k="aprs.path"></label>
<label class="f">Indicativos permitidos <input data-k="aprs.allow" placeholder="vacío = el indicativo base"></label>
<label class="f">Secreto TOTP (base32) <input data-k="aprs.totp" type="password" data-t="pw" placeholder="(sin cambios)" autocomplete="new-password"></label>
<label class="f ck"><input type="checkbox" data-k="aprs.reply"> Contestar con la posición</label><label class="f">Baliza de estado cada min (0 = no) <input data-k="aprs.beaconMin" type="number"></label></div>
<p class="mut">Mensajes «P az el» de los indicativos permitidos, con código TOTP opcional (docs/APRS_CONTROL.md).</p></div>
<div class="c"><h3>Globos (HAB)</h3><div class="fs">
<label class="f">Indicativo del globo <input data-k="hab.call" placeholder="vacío = el que se oiga"></label>
<label class="f ck"><input type="checkbox" data-k="hab.auto"> Seguir solo al oír un globo</label>
<label class="f">Globo por encima de m <input data-k="hab.autoAlt" data-t="i" type="number" step="500"></label>
<label class="f">Esperar tras una orden s <input data-k="hab.holdS" data-t="i" type="number" step="30"></label>
<label class="f">Estimar hasta s <input data-k="hab.predictS" data-t="i" type="number" step="10"></label>
<label class="f">Baliza vieja tras s <input data-k="hab.maxAgeS" data-t="i" type="number" step="60"></label>
<label class="f" data-plat="esp">Altura de la estación m (sin GPS) <input data-k="hab.alt" data-t="i" type="number"></label></div>
<p class="mut">Globo = símbolo APRS «/O», SSID −11 o por encima de esa altura sin ser un avión. Con «Seguir solo», el rotor lo sigue si no está siguiendo otra cosa ni ha recibido órdenes en ese tiempo. Las balizas llegan por la radio LoRa de la placa, el TNC KISS de la Raspberry o la app (orden <code>hab</code>).</p></div>
<div class="c" data-need="aprsfi"><h3>aprs.fi</h3><div class="fs">
<label class="f">Clave de la API <input data-k="aprsfi.key" type="password" data-t="pw" placeholder="(sin cambios)" autocomplete="new-password"></label></div>
<p class="mut">Con la clave de tu cuenta (aprs.fi > Account settings) el botón APRS del Panel busca la última posición de los indicativos que escribas. La API de aprs.fi solo busca por indicativo: no da «estaciones cerca».</p></div>
<div class="c" data-plat="esp"><h3>Radio LoRa</h3><div class="fs">
<label class="f">Chip <select data-k="lora.chip" data-t="i"><option value="0">Ninguno</option><option value="1">SX1262</option><option value="2">SX1268</option><option value="3">SX1276</option><option value="4">SX1278</option></select></label>
<label class="f">Frecuencia MHz <input data-k="lora.freq" type="number" step="0.001"></label><label class="f">Ancho kHz <input data-k="lora.bw" type="number" step="0.1"></label>
<label class="f">SF <input data-k="lora.sf" type="number"></label><label class="f">CR <input data-k="lora.cr" type="number"></label><label class="f">Potencia dBm <input data-k="lora.power" type="number"></label><label class="f">TCXO V <input data-k="lora.tcxo" type="number" step="0.1"></label>
<label class="f">SCK <input data-k="lora.sck" type="number"></label><label class="f">MISO <input data-k="lora.miso" type="number"></label><label class="f">MOSI <input data-k="lora.mosi" type="number"></label><label class="f">CS <input data-k="lora.cs" type="number"></label>
<label class="f">RST <input data-k="lora.rst" type="number"></label><label class="f">IRQ / DIO1 <input data-k="lora.irq" type="number"></label><label class="f">BUSY <input data-k="lora.busy" type="number"></label></div>
<p class="mut">Módulo LoRa externo (433.775 MHz, SF12, CR5 = APRS LoRa europeo).</p></div>
</section>

<section class="pg" id="pg-con"><h2>Conectividad</h2>
<div class="c"><h3>Estado</h3><div class="kv" id="netKv"></div></div>
<div class="c" data-plat="esp"><h3>WiFi</h3><div class="fs">
<label class="f">Modo <select data-k="wifi.mode" data-t="i"><option value="2">Punto de acceso</option><option value="1">Cliente (con AP de rescate)</option><option value="0">Apagada</option></select></label>
<label class="f">SSID <input data-k="wifi.ssid" maxlength="32"></label>
<label class="f">Contraseña <input data-k="wifi.pass" type="password" data-t="pw" placeholder="(sin cambios)" autocomplete="new-password"></label>
<label class="f">Contraseña del AP <input data-k="wifi.apPass" type="password" data-t="pw" placeholder="(sin cambios)" autocomplete="new-password"></label>
<label class="f">Servidor NTP <input data-k="wifi.ntp" maxlength="48"></label></div>
<div class="row"><button onclick="scan()">Buscar redes</button><span class="mut" id="scanSt"></span></div><div id="scanL"></div>
<p class="mut">En <b>Cliente</b> la caja entra en la red de casa y se la encuentra como <b id="hostL">aprs-rotor.local</b> (o por la IP que le dé el router); todo se maneja desde aquí. Si no encuentra la red en 30 s abre su punto de acceso de rescate y sigue buscándola: cuando vuelve, entra y apaga el punto de acceso.</p></div>
<div class="c" data-plat="pi"><h3>WiFi</h3><p class="mut" style="margin:0">La WiFi la gestiona el sistema de la Raspberry Pi (<code>raspi-config</code> / NetworkManager). La hora va por NTPsec (<code>ntp.roa.es</code>).</p></div>
<div class="c"><h3>Bluetooth <span class="mut">· al reiniciar</span></h3><div class="fs">
<label class="f" data-plat="esp">Bluetooth <select data-k="bt.mode" data-t="i" id="btSel"><option value="0">Apagado</option><option value="1">BLE (app)</option><option value="2">SPP (tracker con GS-232)</option></select></label>
<label class="f ck" data-plat="pi"><input type="checkbox" data-k="bt.ble"> BLE para la app</label>
<label class="f ck" data-plat="pi"><input type="checkbox" data-k="bt.spp"> SPP GS-232 (tracker)</label>
<label class="f" data-plat="pi">Adaptador <input data-k="bt.adapter"></label></div>
<p class="mut">Apaga el BLE si el Bluetooth lo usa otro programa (Meshtastic…): la app entra entonces por WiFi (TCP 4534).</p></div>
<div class="c"><h3>Red</h3><div class="fs">
<label class="f ck"><input type="checkbox" data-k="net.rotctld"> rotctld (Hamlib)</label>
<label class="f">Puerto rotctld <input data-k="net.rotctldPort" type="number"></label>
<label class="f">Puerto JSON (app) <input data-k="net.apiPort" type="number"></label>
<label class="f">Puerto WebUI <input data-k="net.webPort" type="number"></label>
<label class="f">Usuario WebUI <input data-k="net.webUser"></label>
<label class="f">Contraseña WebUI <input data-k="net.webPass" type="password" data-t="pw" placeholder="(sin cambios; vacía = el PIN)" autocomplete="new-password"></label></div>
<p class="mut">rotctld (Hamlib NET rotctl, modelo 2) y el protocolo JSON de la app por TCP.</p></div>
<div class="c"><h3>Puertos serie del ordenador</h3><div class="fs">
<label class="f" data-plat="esp">USB <select data-k="usb.proto" data-t="i"><option value="0">GS-232A</option><option value="1">GS-232B</option><option value="2">EasyComm II</option><option value="3">Rot2Prog</option><option value="4">rotctld (texto)</option><option value="5">Registro (log)</option></select></label>
<label class="f" data-plat="pi" style="grid-column:1/-1">Puertos donde la Pi hace de controlador (JSON) <textarea data-k="serialPorts" data-t="json" style="height:70px" placeholder='[{"device":"/dev/rotor-link","proto":1,"baud":9600}]'></textarea></label>
<label class="f">Bluetooth SPP <select data-k="bt.sppProto" data-t="i"><option value="0">GS-232A</option><option value="1">GS-232B</option><option value="2">EasyComm II</option><option value="3">Rot2Prog</option><option value="4">rotctld (texto)</option></select></label></div>
<p class="mut">Protocolo que habla la caja por el USB y por el Bluetooth clásico (SPP) hacia un programa o el tracker.</p></div>
</section>

<section class="pg" id="pg-rot"><h2>Rotor</h2>
<div class="c" data-plat="pi"><div class="fs">
<label class="f">Qué mueve la antena <select data-k="driver" id="piDrv" onchange="rotVis()"><option value="hamlib">Un controlador con Hamlib (rotctld)</option><option value="stepper">Motores paso a paso (Stepper HAT)</option></select></label></div>
<p class="mut" id="piStep">Motores paso a paso: pines, micropasos, reducción, finales de carrera, encoder y TMC2209 en <b>Motores</b>.</p></div>
<div class="c" data-plat="pi" id="piHl"><h3>Hamlib</h3><div class="fs">
<label class="f">Rotor / antena (Hamlib) <select id="selHl" onchange="hlSel(this.value)"><option value="">Otro (número)…</option><option value="1">Dummy (pruebas)</option><option value="seatel">Antena Sea Tel (rotctld local 4543)</option><option value="2">rotctld en red (NET rotctl)</option>
<option value="601">Yaesu GS-232A</option><option value="603">Yaesu GS-232B</option><option value="602">Yaesu / Kenpro GS-232</option><option value="202">EasyComm II</option><option value="204">EasyComm III</option><option value="201">EasyComm I</option>
<option value="901">SPID Rot2Prog</option><option value="902">SPID Rot1Prog</option><option value="405">Green Heron RT-21</option><option value="403">Hy-Gain DCU-1</option><option value="401">Idiom Press Rotor-EZ</option></select></label>
<label class="f">Modelo nº <input data-k="hamlib.model" type="number" id="hlModel"></label>
<label class="f">Puerto <input data-k="hamlib.device" id="hlDev"></label>
<label class="f">Baudios <input data-k="hamlib.speed" type="number" id="hlSpeed"></label>
<label class="f">Opciones (<code>-C</code>) <input data-k="hamlib.conf" placeholder="clave=valor,…"></label><label class="f">Consulta cada ms <input data-k="hamlib.pollMs" type="number"></label>
<label class="f">Puerto interno <input data-k="hamlib.port" type="number"></label><label class="f">Programa rotctld (vacío = el del sistema) <input data-k="hamlib.rotctld"></label>
<label class="f">AZ mín ° (vacío = Hamlib) <input data-k="hamlib.minAz" type="number"></label><label class="f">AZ máx ° <input data-k="hamlib.maxAz" type="number"></label>
<label class="f">EL mín ° <input data-k="hamlib.minEl" type="number"></label><label class="f">EL máx ° <input data-k="hamlib.maxEl" type="number"></label>
<label class="f">Elevación <select data-k="hamlib.hasEl" data-t="tri"><option value="">Lo que diga Hamlib</option><option value="1">Sí</option><option value="0">No (solo acimut)</option></select></label></div>
<p class="mut">Cualquier modelo de Hamlib (<code>rotctl -l</code>). Antena Sea Tel: servicio <code>seatel_rotctld</code> local (<code>install.sh --seatel</code>). Con motores paso a paso (<code>driver</code> stepper) esto no se usa.</p></div>
<div class="c" data-plat="esp"><div class="fs">
<label class="f">Control <select data-k="driver" data-t="i" id="selDrv" onchange="rotVis()"><option value="0">Control directo (relés / puente H)</option><option value="1">Pasarela serie a un controlador</option><option value="2">rotctld de otra caja (red)</option></select></label>
<label class="f" id="rotProto">Controlador <select data-k="serial.proto" data-t="i"><option value="0">Yaesu GS-232A</option><option value="1">Yaesu GS-232B</option><option value="2">EasyComm II</option><option value="3">SPID Rot2Prog</option><option value="4">Bus RS485 propio</option></select></label>
<label class="f" id="rotBaud">Baudios <input data-k="serial.baud" type="number"></label>
<span id="rotSer" style="display:contents">
<label class="f">RX GPIO <input data-k="serial.rx" type="number"></label><label class="f">TX GPIO <input data-k="serial.tx" type="number"></label>
<label class="f">Consulta cada ms <input data-k="serial.pollMs" type="number"></label>
<label class="f ck"><input type="checkbox" data-k="serial.hasEl"> Con elevación</label>
<label class="f">AZ mín ° <input data-k="serial.minAz" type="number"></label><label class="f">AZ máx ° <input data-k="serial.maxAz" type="number"></label><label class="f">EL máx ° <input data-k="serial.maxEl" type="number"></label>
<label class="f ck"><input type="checkbox" data-k="serial.rs485"> RS485 (una trama cada vez)</label><label class="f">DE / RE GPIO (-1 = automático) <input data-k="serial.de" type="number"></label>
<label class="f">Bus: dirección placa <input data-k="serial.busId" type="number"></label><label class="f">Bus: AZ <input data-k="serial.azId" type="number"></label><label class="f">Bus: EL <input data-k="serial.elId" type="number"></label></span>
<label class="f" id="rotHost">IP de la otra caja <input data-k="remote.host"></label>
<label class="f" id="rotPort">Puerto <input data-k="remote.port" type="number"></label></div>
<p class="mut">Control directo con relés y potenciómetro (pines en <b>Control directo</b>), pasarela serie a un controlador comercial (GS-232, EasyComm, SPID; por RS485 en la LCD-7 / 7B) o el rotctld de otra caja por la red (p. ej. la Raspberry Pi con el HAT).</p></div>
<div class="c"><h3>Aparcar y seguir el cielo</h3><div class="fs">
<label class="f">Aparcar AZ ° <input data-k="direct.parkAz" type="number" step="0.1"></label><label class="f">Aparcar EL ° <input data-k="direct.parkEl" type="number" step="0.1"></label>
<label class="f">Aparcar AZ ° <input data-k="park.az" type="number" step="0.1"></label><label class="f">Aparcar EL ° <input data-k="park.el" type="number" step="0.1"></label>
<label class="f ck"><input type="checkbox" data-k="direct.reportMech"> Informar el acimut mecánico (&gt; 360)</label>
<label class="f">Sol / Luna: reapuntar cada ° <input data-k="sky.step" type="number" step="0.01"></label>
<label class="f">Elevación mínima ° <input data-k="sky.minEl" type="number" step="0.5"></label>
<label class="f ck"><input type="checkbox" data-k="sky.refraction"> Con la refracción</label></div></div>
</section>

<section class="pg" id="pg-cal"><h2>Calibración</h2>
<div class="c"><div class="row mut">Lectura en bruto: AZ <b id="raz">-</b> · EL <b id="rel">-</b> <span id="ru"></span></div>
<div class="row"><select id="cax"><option value="az">Acimut</option><option value="el">Elevación</option></select><input id="cdeg" type="number" step="0.1" placeholder="grados" style="width:100px"></div>
<div class="row"><button onclick="cal('a')">Punto A aquí</button><button onclick="cal('b')">Punto B aquí</button><button onclick="here()">Corregir desfase</button></div>
<p class="mut">Lleva el rotor a un tope (p. ej. 0°) y «Punto A»; luego al otro (p. ej. 450°) y «Punto B». «Corregir desfase» hace que la posición actual valga los grados escritos. Se guarda al momento.</p></div>
</section>

<section class="pg" id="pg-gps"><h2>GPS</h2>
<div class="c" data-plat="pi"><div class="fs">
<label class="f ck"><input type="checkbox" data-k="gps.on"> GPS propio (gpsd)</label>
<label class="f">Host <input data-k="gps.host"></label><label class="f">Puerto <input data-k="gps.port" type="number"></label>
<label class="f ck"><input type="checkbox" data-k="gps.hold"> Congelar posición parado</label>
<label class="f">Arranque m/s <input data-k="gps.holdStart" type="number" step="0.01"></label><label class="f">Parada m/s <input data-k="gps.holdStop" type="number" step="0.01"></label><label class="f">Salto m <input data-k="gps.holdM" type="number"></label>
<label class="f">Static hold u-blox <select data-k="gps.ublox"><option value="">no tocar</option><option value="m8">u-blox 8 (Uputronics)</option><option value="m10">u-blox M10 (MAX-M10S)</option><option value="x20">u-blox ZED-X20P</option></select></label>
<label class="f">Velocidad cm/s <input data-k="gps.staticHoldCms" type="number"></label><label class="f">Distancia m <input data-k="gps.staticHoldDistM" type="number"></label>
<label class="f">Puerto del receptor <input data-k="gps.dev"></label><label class="f">Socket de control de gpsd <input data-k="gps.ctrlSock"></label></div>
<p class="mut">Cliente gpsd (Uputronics GPS/RTC HAT; host 127.0.0.1). Su posición manda sobre la de Estación. «Congelar posición parado» evita que el baile del fix mueva el apuntado.</p></div>
<div class="c" data-plat="esp"><div class="fs">
<label class="f ck"><input type="checkbox" data-k="gps.on"> Receptor u-blox en un conector</label>
<label class="f">UART <select data-k="gps.uart" data-t="i"><option value="1">1</option><option value="2">2</option></select></label>
<label class="f">RX GPIO <input data-k="gps.rx" type="number"></label><label class="f">TX GPIO <input data-k="gps.tx" type="number"></label><label class="f">Baudios <input data-k="gps.baud" type="number"></label>
<label class="f">Static hold u-blox <select data-k="gps.ublox"><option value="">no tocar</option><option value="m8">u-blox 8</option><option value="m10">u-blox M10</option><option value="x20">u-blox ZED-X20P</option></select></label>
<label class="f">Velocidad cm/s <input data-k="gps.holdCms" type="number"></label><label class="f">Distancia m <input data-k="gps.holdM" type="number"></label>
<label class="f ck"><input type="checkbox" data-k="lan.hold"> Congelar posición parado</label>
<label class="f">Arranque m/s <input data-k="lan.holdStart" type="number" step="0.01"></label><label class="f">Parada m/s <input data-k="lan.holdStop" type="number" step="0.01"></label><label class="f">Salto m <input data-k="lan.holdM" type="number"></label></div>
<p class="mut">Módulo u-blox en el UART de un conector (TX solo para mandarle el static hold); el UART debe estar libre de la pasarela y del CAT. Su posición manda sobre la de Estación.</p></div>
<div class="c"><h3>Vista <span class="mut">· en este navegador</span></h3><div class="fs">
<label class="f">Coordenadas <select id="selCoord"><option value="dec">Decimal</option><option value="dms">GMS</option><option value="ddm">GM (náutico)</option></select></label>
<label class="f">Unidades <select id="selUnits"><option value="metric">Métrico</option><option value="imperial">Imperial</option><option value="nautical">Náutico</option></select></label></div></div>
</section>


<section class="pg" id="pg-dir"><h2>Control directo</h2>
<div class="c"><h3>Salidas y sensores</h3><div class="fs">
<label class="f">Salidas <select data-k="direct.outMode" data-t="i"><option value="0">Relés (nivel)</option><option value="1">Puente H (IN1 / IN2 con PWM)</option></select></label>
<label class="f ck"><input type="checkbox" data-k="direct.activeHigh"> Activo en alto</label>
<label class="f">Freno GPIO (-1 = no) <input data-k="direct.brakePin" type="number"></label><label class="f">PWM Hz <input data-k="direct.pwmFreq" type="number"></label>
<label class="f ck"><input type="checkbox" data-k="direct.elEnabled"> Eje de elevación</label>
<label class="f">I2C SDA <input data-k="direct.i2cSda" type="number"></label><label class="f">I2C SCL <input data-k="direct.i2cScl" type="number"></label>
<label class="f">ADS1115 dirección <input data-k="direct.adsAddr" type="number"></label>
<label class="f">ADS1115 ganancia <select data-k="direct.adsGain" data-t="i"><option value="0">±6,144 V</option><option value="1">±4,096 V</option><option value="2">±2,048 V</option></select></label>
<label class="f">Placa de relés PCF8574 (dirección) <input data-k="direct.pcfAddr" type="number"></label></div>
<p class="mut">Pines: GPIO de la placa; 100-115 = expansor (C5), 120-127 = placa de relés PCF8574. Direcciones I2C en decimal (0x48 = 72, 0x20 = 32).</p></div>
<div class="c" id="axAz"></div><div class="c" id="axEl"></div>
</section>

<section class="pg" id="pg-rig"><h2>Emisora (CAT)</h2>
<div class="c" data-plat="esp"><div class="fs">
<label class="f">Emisora <select data-k="cat.proto" data-t="i"><option value="0">Sin CAT</option><option value="1">Icom CI-V</option><option value="2">Yaesu (texto: FT-991, FT-710…)</option><option value="3">Yaesu 5 bytes (FT-817/857/897)</option><option value="4">Kenwood / Elecraft</option><option value="5">SDRconnect (SDRplay, red)</option><option value="6">rigctld (SDR++, gqrx, Hamlib; red)</option></select></label>
<label class="f">Nombre <input data-k="cat.model" placeholder="IC-9700"></label>
<label class="f">Baudios <input data-k="cat.baud" type="number"></label><label class="f">RX GPIO <input data-k="cat.rx" type="number"></label><label class="f">TX GPIO <input data-k="cat.tx" type="number"></label>
<label class="f">Dirección CI-V (decimal; A2 = 162) <input data-k="cat.civ" type="number"></label>
<label class="f">Equipo en red <input data-k="cat.host"></label><label class="f">Puerto (0 = el de siempre) <input data-k="cat.port" type="number"></label>
<label class="f">Consulta cada ms <input data-k="cat.pollMs" type="number"></label></div></div>
<div class="c" data-plat="pi"><div class="fs">
<label class="f">Tipo <select data-k="cat.type"><option value="none">Sin CAT</option><option value="hamlib">Hamlib (rigctld local)</option><option value="rigctl">rigctld de la red (SDR++, gqrx)</option><option value="sdrconnect">SDRconnect (SDRplay)</option></select></label>
<label class="f">Nombre <input data-k="cat.name"></label><label class="f">Modelo Hamlib (rigctl -l) <input data-k="cat.model" type="number"></label>
<label class="f" id="rigpick" style="display:none">Elegir emisora (Hamlib de este equipo) <span class="row" style="margin:0"><input id="rigq" placeholder="Buscar: yaesu 891, ic-7300…" style="flex:1;min-width:120px" oninput="rigFill()"><select id="rigsel" style="flex:2;min-width:180px" onchange="rigPick()"></select></span></label>
<label class="f">Puerto <input data-k="cat.device"></label><label class="f" id="portpick" style="display:none">Puertos serie del equipo <select id="portsel" onchange="portPick()"></select></label><label class="f">Baudios <input data-k="cat.speed" type="number"></label><label class="f">CI-V <input data-k="cat.civ"></label>
<label class="f">Equipo en red <input data-k="cat.host"></label><label class="f">Puerto en red <input data-k="cat.port" type="number"></label><label class="f">Consulta cada ms <input data-k="cat.pollMs" type="number"></label>
<label class="f">Opciones Hamlib (<code>-C</code>) <input data-k="cat.conf"></label><label class="f">Puerto interno <input data-k="cat.internalPort" type="number"></label><label class="f">Programa rigctld <input data-k="cat.rigctld"></label></div></div>
<div class="c"><h3>PTT, Doppler y rigctld</h3><div class="fs">
<label class="f ck"><input type="checkbox" data-k="cat.ptt"> Permitir PTT (manteniendo pulsado)</label><label class="f">Límite de emisión s <input data-k="cat.pttMaxS" type="number"></label>
<label class="f">Doppler: resintonizar cada Hz <input data-k="cat.trackStep" type="number"></label>
<label class="f ck" data-plat="esp"><input type="checkbox" data-k="cat.rigctld"> Servidor rigctld</label><label class="f" data-plat="esp">Puerto rigctld <input data-k="cat.rigctldPort" type="number"></label>
<label class="f ck"><input type="checkbox" data-k="cat.server"> Servidor rigctld</label><label class="f">Puerto rigctld <input data-k="cat.serverPort" type="number"></label></div>
<p class="mut">La emisora se maneja en <b>Radio (CAT)</b>, <b>Memorias</b> y <b>Antena</b>. Ver docs/CAT.md.</p></div>
</section>



<section class="pg" id="pg-lan"><h2>Red local</h2>
<div class="c"><div class="fs">
<label class="f">Servidor <select data-k="lan.kind" data-t="i"><option value="0">Ninguno</option><option value="1">NMEA 0183 (TCP)</option><option value="2">gpsd</option><option value="3">Signal K</option></select></label>
<label class="f">Equipo (vacío = el que da la WiFi) <input data-k="lan.host"></label><label class="f">Puerto <input data-k="lan.port" type="number"></label>
<label class="f">NMEA por UDP, puerto (0 = no) <input data-k="lan.udp" type="number"></label>
<label class="f">Clave de OpenWeatherMap <input data-k="lan.owmKey" type="password" data-t="pw" placeholder="(sin cambios)" autocomplete="new-password"></label>
<label class="f ck"><input type="checkbox" data-k="lan.wind"> Usar su viento</label><label class="f ck"><input type="checkbox" data-k="lan.pos"> Usar su posición</label>
<label class="f ck"><input type="checkbox" data-k="lan.heading"> Acimut verdadero con el rumbo (barco / coche)</label><label class="f">Reapuntar cada ° de rumbo <input data-k="lan.headStep" type="number" step="0.5"></label>
<label class="f ck"><input type="checkbox" data-k="lan.magAuto"> Declinación del WMM</label><label class="f">Declinación fija ° (E +) <input data-k="lan.magVar" type="number" step="0.1"></label></div>
<p class="mut">Datos del barco o de la estación por la WiFi (NMEA 0183, gpsd, Signal K): viento para la protección, posición y rumbo. Ver el manual, apartado 19.</p></div>
<div class="c"><h3>Receptores AIS y ADS-B</h3><div class="fs">
<label class="f">AIS por TCP: equipo <input data-k="ais.host" placeholder="vacío = no"></label><label class="f">Puerto <input data-k="ais.port" data-t="i" type="number"></label>
<label class="f">AIS por UDP, puerto (0 = no) <input data-k="ais.udp" data-t="i" type="number"></label>
<label class="f">ADS-B (SBS / BaseStation): equipo <input data-k="adsb.host" placeholder="vacío = no"></label><label class="f">Puerto <input data-k="adsb.port" data-t="i" type="number"></label></div>
<p class="mut">AIS: NMEA <code>!AIVDM</code> de cualquier receptor —AIS-catcher (servidor TCP con <code>-S 5012</code>, o UDP con <code>-u &lt;ip de la caja&gt; &lt;puerto&gt;</code>), AIS dispatcher de AISHub (UDP a la caja), OpenCPN…— o ya decodificado en JSON (AIS-catcher con <code>JSON_FULL on</code> en esa salida); la caja reconoce el formato sola. ADS-B: puerto SBS de fr24feed de Flightradar24 (30003, activado en su configuración), dump1090 o readsb. Llenan las listas de los botones AIS y ADS-B del Panel; lo que llegue por la red local (arriba) o el NMEA 2000 también cuenta. <span id="trfSt"></span></p></div>
</section>

<section class="pg" id="pg-wind"><h2>Viento</h2>
<div class="c"><div class="fs">
<label class="f ck"><input type="checkbox" data-k="wind.on"> Aparcar con viento fuerte</label>
<label class="f">Aparcar con racha m/s <input data-k="wind.park" type="number" step="0.5"></label><label class="f">Volver por debajo de m/s <input data-k="wind.resume" type="number" step="0.5"></label>
<label class="f">…y tras min <input data-k="wind.hold" type="number"></label>
<label class="f">Anemómetro GPIO (-1 = no) <input data-k="wind.anemoPin" type="number"></label><label class="f">km/h por Hz <input data-k="wind.kmhPerHz" type="number" step="0.01"></label>
<label class="f ck"><input type="checkbox" data-k="wind.pullup"> Resistencia interna</label></div>
<p class="mut">Sin anemómetro, el viento llega de la app, de la red local u OpenWeatherMap. Anemómetro de cazoletas: ampolla reed a masa (Misol / Fine Offset 2,4 km/h por Hz; Davis 6410 3,62).</p></div>
</section>

<section class="pg" id="pg-sens"><h2>Sensores</h2>
<div class="c" data-plat="esp" data-need="imuHw"><h3>IMU de la placa</h3><div class="fs">
<label class="f">Uso <select data-k="imu.use" data-t="i"><option value="0">Solo ver</option><option value="1">Actitud de la base</option></select></label>
<label class="f">Eje a lo largo del brazo <select data-k="imu.axis" data-t="i"><option value="0">X</option><option value="1">Y</option><option value="2">Z</option></select></label>
<label class="f">Sentido <select data-k="imu.sign" data-t="i"><option value="1">Normal</option><option value="-1">Invertido</option></select></label></div>
<p class="mut">QMI8658 de la C5 y la AMOLED: inclinómetro (elevación con <code>direct.el.sensor</code> 3) o actitud de la base.</p></div>
<div class="c" data-plat="esp" data-need="canHw"><h3>Bus CAN (NMEA 2000)</h3><div class="fs">
<label class="f ck"><input type="checkbox" data-k="can.on"> Escuchar el CAN</label>
<label class="f">Velocidad <select data-k="can.kbps" data-t="i"><option value="125">125 kbps</option><option value="250">250 kbps (NMEA 2000)</option><option value="500">500 kbps</option><option value="1000">1000 kbps</option></select></label></div>
<p class="mut">LCD-7 / 7B: rumbo, viento, posición y hora del bus a la red local. Con el CAN encendido, el USB nativo deja de ir.</p></div>
<div class="c"><h3>Compensación de actitud</h3><div class="fs">
<label class="f ck"><input type="checkbox" data-k="att.on"> Compensar escora / cabeceo / giro</label><label class="f">Reapuntar cada ° <input data-k="att.step" type="number" step="0.1"></label><label class="f">Dato viejo tras s <input data-k="att.staleS" type="number" step="0.5"></label>
<label class="f">Signo escora <select data-k="att.rollSign" data-t="i"><option value="1">+</option><option value="-1">−</option></select></label><label class="f">Signo cabeceo <select data-k="att.pitchSign" data-t="i"><option value="1">+</option><option value="-1">−</option></select></label><label class="f">Signo giro <select data-k="att.yawSign" data-t="i"><option value="1">+</option><option value="-1">−</option></select></label>
<label class="f ck"><input type="checkbox" data-k="att.level"> Nivelar con el 3.er eje (cross-level)</label><label class="f">Signo del eje X <select data-k="att.xSign" data-t="i"><option value="1">+</option><option value="-1">−</option></select></label>
<label class="f">Cero escora ° <input data-k="att.rollZero" type="number" step="0.1"></label><label class="f">Cero cabeceo ° <input data-k="att.pitchZero" type="number" step="0.1"></label><label class="f">Cero giro ° <input data-k="att.yawZero" type="number" step="0.1"></label></div>
<div class="row"><button onclick="cmd({c:'att',zero:true})">Tara (cero aquí)</button></div><p class="mut">Ver docs/ATTITUDE.md.</p></div>
<div class="c" data-need="gyroHw"><h3>Giroscopios junto a la antena</h3><div class="fs">
<label class="f ck"><input type="checkbox" data-k="gyro.on"> Usar los giroscopios</label>
<label class="f">Llegan por <select data-k="gyro.src" data-t="i"><option value="1">NMEA 2000 (CAN)</option><option value="2">RS485 Modbus (WitMotion)</option></select></label>
<label class="f">Base (mástil): dirección <input data-k="gyro.base" data-t="i" type="number" min="-1" max="253"></label>
<label class="f">Cabeza (antena): dirección <input data-k="gyro.head" data-t="i" type="number" min="-1" max="253"></label>
<label class="f">Sentido de la base <select data-k="gyro.baseSign" data-t="i"><option value="1">Horario</option><option value="-1">Antihorario</option></select></label>
<label class="f">Sentido de la cabeza <select data-k="gyro.headSign" data-t="i"><option value="1">Horario</option><option value="-1">Antihorario</option></select></label>
<label class="f">Cero de la base ° <input data-k="gyro.baseOff" type="number" step="0.1"></label>
<label class="f">Cero de la cabeza ° <input data-k="gyro.headOff" type="number" step="0.1"></label>
<label class="f">Cero de elevación ° <input data-k="gyro.elOff" type="number" step="0.1"></label>
<label class="f">Compás corrige en s <input data-k="gyro.tau" type="number" step="1"></label>
<label class="f">Anticipación ms <input data-k="gyro.leadMs" data-t="i" type="number" step="50"></label>
<label class="f">Reapuntar cada ° <input data-k="gyro.step" type="number" step="0.1"></label>
<label class="f ck"><input type="checkbox" data-k="gyro.hold"> Sujetar la antena contra el viento</label>
<label class="f">Margen ° <input data-k="gyro.tol" type="number" step="0.1"></label>
<label class="f">Corrección máxima ° <input data-k="gyro.maxCorr" type="number" step="1"></label>
<label class="f">Fallo SLIP a ° <input data-k="gyro.slip" type="number" step="1"></label>
<label class="f" data-plat="esp">UART <select data-k="gyro.uart" data-t="i"><option value="1">1</option><option value="2">2</option></select></label>
<label class="f" data-plat="esp">RX (GPIO) <input data-k="gyro.rx" data-t="i" type="number"></label>
<label class="f" data-plat="esp">TX (GPIO) <input data-k="gyro.tx" data-t="i" type="number"></label>
<label class="f" data-plat="esp">DE / RE (GPIO, −1 automático) <input data-k="gyro.de" data-t="i" type="number"></label>
<label class="f" data-plat="pi">Interfaz CAN <input data-k="gyro.can"></label>
<label class="f" data-plat="pi">Puerto RS485 <input data-k="gyro.dev"></label>
<label class="f">Baudios RS485 <input data-k="gyro.baud" data-t="i" type="number"></label></div>
<div class="row"><button onclick="cmd({c:'gyro',zero:true})">Cero de la cabeza (la antena está donde dice el rotor)</button></div>
<p class="mut">Base: con el compás da el rumbo rápido para apuntar adelantado. Cabeza: mide hacia dónde apunta la antena y la sujeta si el viento la gira (fallo <b>SLIP</b> si no puede). Por NMEA 2000: el origen de cada nodo (PGN 127257 / 127251; en las placas, con el CAN encendido). Por RS485: la dirección Modbus de cada IMU (0x50 = 80, 0x51 = 81). −1 = ese sensor no está. Ver docs/GYRO.md.</p></div>
</section>

<section class="pg" id="pg-sd"><h2>microSD</h2>
<div class="c"><div class="fs">
<label class="f ck"><input type="checkbox" data-k="log.sd"> Registro de movimientos</label>
<label class="f">Una línea cada s <input data-k="log.everyS" type="number"></label><label class="f">Guardar días (0 = todo) <input data-k="log.keepDays" type="number"></label>
<label class="f">CS de relleno GPIO <input data-k="log.cs" type="number"></label></div>
<p class="mut" id="sdInfo"></p><p class="mut"><a href="/sd" target="_blank">Ficheros de la microSD</a> (registro diario y barridos).</p></div>
</section>


<section class="pg" id="pg-mot"><h2>Motores paso a paso</h2>
<div class="c"><h3>General</h3><div class="fs">
<label class="f">gpiochip (-1 = el del conector) <input data-k="stepper.chip" type="number"></label>
<label class="f">ENABLE activo <select data-k="stepper.enActive" data-t="i"><option value="1">Alto (Rev2.1)</option><option value="0">Bajo</option></select></label>
<label class="f ck"><input type="checkbox" data-k="stepper.modePins"> Micropasos por software (resistencias de 0 Ω)</label>
<label class="f ck"><input type="checkbox" data-k="stepper.homeOnStart"> Buscar los finales de carrera al arrancar</label>
<label class="f">AZ mín ° <input data-k="stepper.minAz" type="number" step="0.1"></label><label class="f">AZ máx ° <input data-k="stepper.maxAz" type="number" step="0.1"></label>
<label class="f">EL mín ° <input data-k="stepper.minEl" type="number" step="0.1"></label><label class="f">EL máx ° <input data-k="stepper.maxEl" type="number" step="0.1"></label>
<label class="f">Inclinación mín ° <input data-k="stepper.minX" type="number" step="0.01"></label><label class="f">Inclinación máx ° <input data-k="stepper.maxX" type="number" step="0.01"></label></div>
<p class="mut">Waveshare Stepper Motor HAT (DRV8825) o TMC2209. El perfil de antena (Antena) se pone encima de esto. Ver docs/RASPBERRY_HATS.md.</p></div>
<div class="c" id="stAz"></div><div class="c" id="stEl"></div><div class="c" id="stX"></div>
</section>

<section class="pg" id="pg-sky"><h2>Cielo y satélites</h2>
<div class="c"><h3>Satélites</h3><div class="fs">
<label class="f" style="grid-column:span 2">Datos (TLE) <input data-k="sat.tleUrl"></label><label class="f">Refrescar cada h (0 = no) <input data-k="sat.refreshH" type="number" step="0.5"></label>
<label class="f">Pasos en las próximas h <input data-k="sat.horizonH" type="number" step="0.5"></label><label class="f ck"><input type="checkbox" data-k="sat.amsat"> Activos de AMSAT</label>
<label class="f" style="grid-column:span 2">AMSAT Status <input data-k="sat.amsatUrl"></label></div></div>
<div class="c"><h3>Punto a punto (P2P)</h3><div class="fs">
<label class="f">Posición del otro extremo <select data-k="p2p.src"><option value="fixed">Fija (locator o coordenadas)</option><option value="net">De la red (app)</option><option value="aprs">De su baliza APRS</option></select></label>
<label class="f">Locator <input data-k="p2p.loc"></label><label class="f">Latitud <input data-k="p2p.lat" type="number" step="0.00001"></label><label class="f">Longitud <input data-k="p2p.lon" type="number" step="0.00001"></label><label class="f">Altitud m <input data-k="p2p.alt" type="number"></label>
<label class="f">Indicativo (APRS) <input data-k="p2p.call" data-t="u"></label><label class="f ck"><input type="checkbox" data-k="p2p.curv"> Curvatura terrestre</label></div>
<div class="row"><button onclick="cmd({c:'track',t:'p2p'})">Apuntar al otro extremo</button></div><p class="mut">Ver docs/P2P.md.</p></div>
<div class="c"><h3>Barrido por deriva (H1)</h3><div class="fs">
<label class="f">Declinación desde ° <input data-k="drift.decStart" type="number"></label><label class="f">hasta ° <input data-k="drift.decEnd" type="number"></label><label class="f">paso ° <input data-k="drift.decStep" type="number" step="0.5"></label>
<label class="f">Espera en cada una s <input data-k="drift.dwell" type="number"></label><label class="f" style="grid-column:span 2">CSV <input data-k="drift.csv"></label></div></div>
<div class="c"><h3>Auto-pico con el SDR</h3><div class="fs">
<label class="f">Sonda: equipo <input data-k="peak.host"></label><label class="f">Puerto <input data-k="peak.port" type="number"></label>
<label class="f">Tipo <select data-k="peak.kind"><option value="line">Una línea con el número</option><option value="rigctl">rigctld (l STRENGTH)</option></select></label><label class="f">Pregunta <input data-k="peak.query"></label>
<label class="f">Medio lado ° <input data-k="peak.span" type="number" step="0.1"></label><label class="f">Paso ° <input data-k="peak.step" type="number" step="0.1"></label><label class="f">Espera s <input data-k="peak.dwell" type="number" step="0.1"></label></div>
<p class="mut">Sin sonda, el auto-pico usa el S-meter del CAT (Antena).</p></div>
<div class="c"><h3>Inmarsat y modelo de apuntado</h3><div class="fs">
<label class="f">Inmarsat: longitud ° (E +) <input data-k="inmarsat.lon" type="number" step="0.1"></label><label class="f">Nombre <input data-k="inmarsat.name"></label>
<label class="f ck"><input type="checkbox" data-k="pointing.on"> Aplicar el modelo de apuntado</label></div>
<p class="mut" id="ptCoef"></p><p class="mut">Las referencias se toman en Antena.</p></div>
</section>

<section class="pg" id="pg-adv"><h2>Avanzado</h2>
<div class="c" data-need="fwnet"><h3>Actualizar desde la red</h3>
<div class="row"><button onclick="fwOp('check')">Buscar actualización</button><button id="fwInst" style="display:none" onclick="fwInstall()"></button><span id="fwSt" class="mut"></span></div>
<p class="mut">Busca la última versión publicada para esta placa (instalador web de APRS LoRa+), la baja, comprueba su SHA-256, la graba y reinicia. Hace falta que la caja esté en una red con internet (modo Cliente). El rotor se para mientras se graba.</p></div>
<div class="c"><div class="row"><button onclick="loadCfg()">Leer</button><button onclick="saveCfg()">Guardar y reiniciar</button><a id="fwUpd" href="/update" style="display:none"><button type="button">Actualizar firmware</button></a></div>
<textarea id="cfg" spellcheck="false"></textarea>
<p class="mut">La configuración entera (referencia en docs/CONFIG.md). Las contraseñas aparecen: no compartas esta página.</p></div>
</section>

<section class="pg" id="pg-info"><h2>Información</h2><div class="c"><div class="kv" id="infoKv"></div></div></section>

<section class="pg" id="pg-about"><h2>Acerca de</h2><div class="c">
<p class="mut" id="buildInfo"></p>
<p>APRS LoRa+ Rotor &middot; &copy; 2026 Manuel - EA7JRS</p>
<p><b>APRS LoRa+</b>: <a href="https://ea7jrs.github.io/APRS-LoRa-Plus/" target="_blank" rel="noopener">ea7jrs.github.io/APRS-LoRa-Plus</a> (instalador y proyecto: tracker, app Android, rotor, gateway y display).</p>
<p><a class="btn-donate" href="https://paypal.me/ea7jrs" target="_blank" rel="noopener" title="paypal.me/ea7jrs"><svg xmlns="http://www.w3.org/2000/svg" width="18" height="18" viewBox="0 0 24 24" fill="currentColor" aria-hidden="true"><path d="M15.607 4.653H8.941L6.645 19.251H1.82L4.862 0h7.995c3.754 0 6.375 2.294 6.473 5.513-.648-.478-2.105-.86-3.722-.86m6.57 5.546c0 3.41-3.01 6.853-6.958 6.853h-2.493L11.595 24H6.74l1.845-11.538h3.592c4.208 0 7.346-3.634 7.153-6.949a5.24 5.24 0 0 1 2.848 4.686M9.653 5.546h6.408c.907 0 1.942.222 2.363.541-.195 2.741-2.655 5.483-6.441 5.483H8.714Z"/></svg>Donate · PayPal.me</a></p>
<p class="mut">Compatible con Hamlib (rotctld, rigctld), Yaesu GS-232A/B, SPID Rot2Prog y EasyComm II; CAT: Icom CI-V, Yaesu, Kenwood / Elecraft, SDRconnect (SDRplay) y rigctl. Librerías: NimBLE-Arduino, RadioLib, ArduinoJson; en la Raspberry Pi, rotctld de Hamlib. Licencia GPL-3.0-or-later.</p>
<p class="mut">Símbolo APRS del globo: conjunto de aprs.fi (<a href="https://github.com/hessu/aprs-symbols" target="_blank" rel="noopener">hessu/aprs-symbols</a>), Heikki Hannikainen OH7LZB, CC BY-SA 2.0.</p></div>
<div class="c" id="updc" style="display:none"><h3>Actualización</h3>
<p id="updInst"></p><p id="updSt" class="mut"></p>
<div class="row"><button type="button" id="updChk" onclick="updCheck()">Buscar actualización</button><button type="button" id="updNow" onclick="doUpdate()">Actualizar ahora</button><span class="mut" id="updMsg"></span></div>
<div class="row"><label><input type="checkbox" id="updNt" onchange="updSet()"> Avisar cuando haya una versión nueva</label></div>
<div class="row"><label>Modo <select id="updAu" onchange="updSet()"><option value="0">Manual</option><option value="1">Automática</option></select></label>
<label>Desde las <select id="updFr" onchange="updSet()"></select></label><label>hasta las <select id="updTo" onchange="updSet()"></select></label></div>
<p class="mut">Con el aviso o el modo automático, el equipo mira en GitHub al arrancar y cada 6 horas. En automático instala la versión nueva dentro de esa franja (hora local), con el reloj en hora y el rotor quieto; el programa se reinicia.</p>
<p class="mut"><i>Buscar actualización</i> mira en GitHub si hay una versión nueva; no cambia nada. <i>Actualizar ahora</i> la descarga en la carpeta del código, vuelve a instalar con las mismas opciones y reinicia el servicio: tarda uno o dos minutos y la página se recarga sola. La configuración se conserva. Esta página no pide más contraseña que la de la WebUI: quien entra puede actualizar.</p></div></section>
</main></div>

<div id="satModal" style="display:none;position:fixed;inset:0;background:rgba(0,0,0,.55);z-index:50;align-items:center;justify-content:center;padding:16px">
<div style="background:var(--card);border:1px solid var(--bd);border-radius:12px;max-width:430px;width:100%;max-height:82vh;display:flex;flex-direction:column">
<div style="display:flex;align-items:center;justify-content:space-between;padding:12px 16px;border-bottom:1px solid var(--bd)"><b>Elegir satélite</b><button onclick="satClose()" style="padding:4px 10px">×</button></div>
<div style="padding:10px 16px 6px"><input id="satSearch" placeholder="Buscar…" oninput="satRender()" style="width:100%"></div>
<div style="padding:0 16px 8px"><div id="satChips" style="display:flex;gap:6px;flex-wrap:wrap"></div></div>
<div id="satList" style="overflow:auto;padding:0 8px 6px"></div>
<div style="display:flex;justify-content:space-between;align-items:center;gap:8px;padding:10px 16px;border-top:1px solid var(--bd)"><span id="satMeta" class="mut" style="font-size:12px"></span><button onclick="satUpdate()" style="padding:6px 10px">Actualizar TLE</button></div></div></div>
<div id="modal"><div><p id="modalT" style="margin:0 0 12px"></p><button id="modalB" onclick="$('modal').style.display='none'" style="display:none">Cerrar</button></div></div>
<div id="toast"></div>
<script>
const $=id=>document.getElementById(id);let pos={},lim={minAz:0,maxAz:360},INFO=null,CFG=null,PI=false,DIRTY={};
const sleep=ms=>new Promise(r=>setTimeout(r,ms));
async function api(lines){const r=await fetch('/api',{method:'POST',body:lines.map(o=>JSON.stringify(o)).join('\n')+'\n'});if(!r.ok)throw r.status;return r.json()}
async function cmd(o){try{const r=await api([o]);const e=r.find(x=>x.e=='err');if(e)toast(e.c+': '+e.m);return r}catch(e){toast('Sin conexión')}}
function toast(t){const e=$('toast');e.textContent=t;e.style.display='block';clearTimeout(toast.t);toast.t=setTimeout(()=>e.style.display='none',3000)}
function modal(t,close){$('modalT').textContent=t;$('modalB').style.display=close?'':'none';$('modal').style.display='flex'}
function sEsc(s){return (s+'').replace(/&/g,'&amp;').replace(/</g,'&lt;').replace(/>/g,'&gt;')}
// ---- Vista: formato de coordenadas y unidades (en el navegador)
function gP(k,d){try{var v=localStorage.getItem(k);if(v)return v}catch(e){}return d}
const coordPref=()=>gP('rotor-coord','dec'),unitPref=()=>gP('rotor-units','metric');
function z2(n){n=''+n;return n.length<2?'0'+n:n}
function dms(v,P,N,dw){var h=v<0?N:P;v=Math.abs(v);var d=Math.floor(v),m=(v-d)*60,s=(m-Math.floor(m))*60;m=Math.floor(m);s=Math.round(s*100)/100;if(s>=60){s-=60;m++}if(m==60){m=0;d++}d=''+d;while(d.length<dw)d='0'+d;var ss=s.toFixed(2);if(s<10)ss='0'+ss;return d+'°'+z2(m)+"'"+ss+'"'+h}
function ddm(v,P,N,dw){var h=v<0?N:P;v=Math.abs(v);var d=Math.floor(v),m=(v-d)*60;d=''+d;while(d.length<dw)d='0'+d;return d+'°'+(m<10?'0':'')+m.toFixed(3)+"'"+h}
function fmtLL(la,lo){var f=coordPref();if(f=='dms')return dms(la,'N','S',2)+'<br>'+dms(lo,'E','W',3);if(f=='ddm')return ddm(la,'N','S',2)+'<br>'+ddm(lo,'E','W',3);return la.toFixed(6)+', '+lo.toFixed(6)}
function fmtAlt(m){return unitPref()=='metric'?Math.round(m)+' m':Math.round(m*3.28084)+' ft'}
function fmtDist(km){var u=unitPref();if(u=='imperial')return (km*0.621371).toFixed(km<16?2:1)+' mi';if(u=='nautical')return (km*0.539957).toFixed(km<16?2:1)+' NM';return km<1?Math.round(km*1000)+' m':km.toFixed(km<16?2:1)+' km'}
function loc6(la,lo){lo+=180;la+=90;var A=65,a=97;return String.fromCharCode(A+Math.floor(lo/20))+String.fromCharCode(A+Math.floor(la/10))+Math.floor((lo%20)/2)+Math.floor(la%10)+String.fromCharCode(a+Math.floor((lo%2)*12))+String.fromCharCode(a+Math.floor((la%1)*24))}
// ---- Paginas (categorias a la izquierda, como el tracker y el menu ⚙ de la pantalla)
function show(pg){if(pg==='aprsp')pg='sta';const sp=pg==='split'&&!(INFO&&INFO.caps&&!INFO.caps.cat);if(!sp&&!$('pg-'+pg))pg='main';document.body.classList.toggle('split',sp);
document.querySelectorAll('.pg').forEach(x=>x.classList.toggle('on',sp?(x.id==='pg-main'||x.id==='pg-cat'):x.id==='pg-'+pg));if(!sp&&pg==='split')pg='main';document.querySelectorAll('.nav').forEach(b=>b.classList.toggle('on',b.dataset.pg===pg));try{history.replaceState(null,'','#'+pg)}catch(e){}
if(pg=='con')netRender();if(pg=='adv')loadCfg();else if(pg=='ant'&&PI)antLoad();else if(pg=='mem')memLoad();else if(pg=='rig'&&PI)rigLoad();else if(pg=='info')infoRender();if(pg=='main'||sp)setTimeout(paint,0)}
// Pantalla completa (botón ⛶ de la cabecera, en todas las páginas). Safari del iPad con el prefijo webkit; el del iPhone no la tiene.
const FS={el:()=>document.fullscreenElement||document.webkitFullscreenElement,on:()=>{const d=document.documentElement;return d.requestFullscreen?d.requestFullscreen():d.webkitRequestFullscreen&&d.webkitRequestFullscreen()},
off:()=>document.exitFullscreen?document.exitFullscreen():document.webkitExitFullscreen&&document.webkitExitFullscreen()};
const FSOK=!!(document.fullscreenEnabled||document.webkitFullscreenEnabled);
// En todas las páginas. Sin la API (Safari del iPhone): se explica cómo abrirla sin barras, desde la pantalla de inicio.
$('fsBtn').addEventListener('click',()=>{if(!FSOK){toast(navigator.standalone?'Ya está a pantalla completa':'Este navegador no deja: en el iPhone, Compartir > Añadir a pantalla de inicio y ábrela desde ahí');return}
try{const r=FS.el()?FS.off():FS.on();if(r&&r.catch)r.catch(()=>toast('El navegador no ha dejado pasar a pantalla completa'))}catch(e){}});
function fsMark(){const f=!!FS.el();$('fsBtn').classList.toggle('on',f);$('fsBtn').title=f?'Salir de pantalla completa':'Pantalla completa';
$('fsIco').setAttribute('d',f?'M5.5 0a.5.5 0 0 1 .5.5v4A1.5 1.5 0 0 1 4.5 6h-4a.5.5 0 0 1 0-1h4a.5.5 0 0 0 .5-.5v-4a.5.5 0 0 1 .5-.5m5 0a.5.5 0 0 1 .5.5v4a.5.5 0 0 0 .5.5h4a.5.5 0 0 1 0 1h-4A1.5 1.5 0 0 1 10 4.5v-4a.5.5 0 0 1 .5-.5M0 10.5a.5.5 0 0 1 .5-.5h4A1.5 1.5 0 0 1 6 11.5v4a.5.5 0 0 1-1 0v-4a.5.5 0 0 0-.5-.5h-4a.5.5 0 0 1-.5-.5m10 1a1.5 1.5 0 0 1 1.5-1.5h4a.5.5 0 0 1 0 1h-4a.5.5 0 0 0-.5.5v4a.5.5 0 0 1-1 0z':'M1.5 1a.5.5 0 0 0-.5.5v4a.5.5 0 0 1-1 0v-4A1.5 1.5 0 0 1 1.5 0h4a.5.5 0 0 1 0 1zM10 .5a.5.5 0 0 1 .5-.5h4A1.5 1.5 0 0 1 16 1.5v4a.5.5 0 0 1-1 0v-4a.5.5 0 0 0-.5-.5h-4a.5.5 0 0 1-.5-.5M.5 10a.5.5 0 0 1 .5.5v4a.5.5 0 0 0 .5.5h4a.5.5 0 0 1 0 1h-4A1.5 1.5 0 0 1 0 14.5v-4a.5.5 0 0 1 .5-.5m15 0a.5.5 0 0 1 .5.5v4a1.5 1.5 0 0 1-1.5 1.5h-4a.5.5 0 0 1 0-1h4a.5.5 0 0 0 .5-.5v-4a.5.5 0 0 1 .5-.5');setTimeout(paint,50)}
['fullscreenchange','webkitfullscreenchange'].forEach(ev=>document.addEventListener(ev,fsMark));
document.querySelectorAll('.nav').forEach(b=>b.addEventListener('click',()=>{show(b.dataset.pg);sideTouch()}));
// Columna de ajustes: la abre / cierra la rueda dentada; se recoge sola a los 10 s sin tocarla
let sideT=0;
function sideOpen(on){const sd=$('side'),g=$('cfgBtn');sd.classList.toggle('open',on);g.classList.toggle('on',on);g.setAttribute('aria-expanded',on?'true':'false');clearTimeout(sideT);if(on)sideT=setTimeout(()=>sideOpen(false),10000)}
function sideTouch(){if($('side').classList.contains('open')){clearTimeout(sideT);sideT=setTimeout(()=>sideOpen(false),10000)}}
$('cfgBtn').addEventListener('click',e=>{e.stopPropagation();sideOpen(!$('side').classList.contains('open'))});
['pointermove','pointerdown','wheel','keydown','focusin'].forEach(ev=>$('side').addEventListener(ev,sideTouch,{passive:true}));
document.addEventListener('keydown',e=>{if(e.key==='Escape')sideOpen(false)});
function needs(){const c=(INFO&&INFO.caps)||{};const ok={cat:!!c.cat,cal:!!c.cal,ant:!!c.cat||PI,sd:!!c.sd,imuHw:!!c.imuHw,canHw:!!c.canHw,fwnet:!!c.fwnet,gyroHw:!!c.gyroHw,obj:!!c.obj,aprsfi:!!c.aprsfi};
document.querySelectorAll('[data-plat],[data-need]').forEach(e=>{const p=!e.dataset.plat||(e.dataset.plat=='pi')==PI,n=!e.dataset.need||ok[e.dataset.need];e.style.display=p&&n?'':'none'});
if(CFG)rotVis();$('lcdc').style.display=c.lcd?'':'none';if($('fwUpd'))$('fwUpd').style.display=PI?'none':'';$('updc').style.display=c.update?'':'none';if(c.update&&!UPD)updGet();
const bs=$('btSel');if(bs&&!PI){[...bs.options].forEach(o=>{o.hidden=(o.value=='1'&&!c.ble)||(o.value=='2'&&!c.spp)})}}
// ---- Ajustes: un solo Guardar (como el tracker). Los campos con data-k son claves de la configuracion; los que no
// existen en este equipo se ocultan. Al guardar se lee la configuracion actual, se le ponen los cambios y se reinicia.
function getK(o,p){return p.split('.').reduce((a,k)=>a==null?undefined:a[k],o)}
function setK(o,p,v){const ks=p.split('.');let a=o;for(let i=0;i<ks.length-1;i++){if(a[ks[i]]==null||typeof a[ks[i]]!='object')a[ks[i]]={};a=a[ks[i]]}a[ks[ks.length-1]]=v}
function readEl(el){const t=el.dataset.t;if(el.type=='checkbox')return el.checked;if(t=='arr')return el.value.split(/[ ,;]+/).filter(Boolean).map(Number);if(t=='tri')return el.value===''?null:el.value=='1';if(t=='json'){try{return JSON.parse(el.value)}catch(e){return undefined}}if(t=='i')return parseInt(el.value);if(t=='u')return el.value.trim().toUpperCase();if(el.type=='number')return el.value===''?null:+el.value;return el.value}
async function cfgGet(){const r=await api([{c:'cfgget'}]);return JSON.parse(r.filter(x=>x.e=='cfg').map(x=>x.d).join(''))}
function axisHtml(ax,t){const F=(k,l,a)=>'<label class="f">'+l+' <input data-k="direct.'+ax+'.'+k+'" type="number"'+(a||'')+'></label>';
return '<h3>'+t+'</h3><div class="fs">'+F('pinA','Relé CW / UP (IN1)')+F('pinB','Relé CCW / DOWN (IN2)')+F('pinPwm','PWM velocidad (-1 = no)')+
'<label class="f">Sensor <select data-k="direct.'+ax+'.sensor" data-t="i"><option value="0">ADC de la placa</option><option value="1">ADS1115</option><option value="2">Sin sensor (manual)</option>'+(ax=='el'?'<option value="3">IMU de la placa</option>':'')+'</select></label>'+
F('adcPin','ADC GPIO')+F('adsCh','Canal ADS1115')+F('min','Mínimo °',' step="0.1"')+F('max','Máximo °',' step="0.1"')+F('deadband','Banda muerta °',' step="0.1"')+F('restart','Rearranque °',' step="0.1"')+F('slowZone','Zona lenta °',' step="0.1"')+
F('minSpeed','Velocidad mín (0-1)',' step="0.01"')+F('maxSpeed','Velocidad máx (0-1)',' step="0.01"')+F('rampMs','Rampa ms')+F('reverseMs','Pausa al invertir ms')+F('stallMs','Atasco: ms')+F('stallDeg','Atasco: °',' step="0.1"')+F('brakeMs','Freno ms')+F('filter','Filtro (0-1)',' step="0.01"')+F('limitMargin','Margen de los topes °',' step="0.1"')+
F('rawA','Calibración: lectura A',' step="0.1"')+F('degA','Calibración: ° A',' step="0.1"')+F('rawB','Calibración: lectura B',' step="0.1"')+F('degB','Calibración: ° B',' step="0.1"')+'</div>'}
$('axAz').innerHTML=axisHtml('az','Acimut');$('axEl').innerHTML=axisHtml('el','Elevación');
function stHtml(ax,t){const k=x=>'stepper.'+ax+'.'+x,N=(x,l,st)=>'<label class="f">'+l+' <input data-k="'+k(x)+'" type="number"'+(st?' step="'+st+'"':'')+'></label>',C=(x,l)=>'<label class="f ck"><input type="checkbox" data-k="'+k(x)+'"> '+l+'</label>',T=(x,l)=>'<label class="f">'+l+' <input data-k="'+k(x)+'"></label>';
return '<h3>'+t+'</h3><div class="fs">'+C('on','Eje en uso')+N('dir','DIR GPIO')+N('step','STEP GPIO')+N('en','ENABLE GPIO')+'<label class="f">MODE GPIO (tres, con comas) <input data-k="'+k('mode')+'" data-t="arr"></label>'+C('invert','Sentido invertido')+
'<label class="f">ENABLE activo <select data-k="'+k('enActive')+'" data-t="i"><option value="1">Alto</option><option value="0">Bajo</option></select></label>'+N('stepsRev','Pasos por vuelta')+N('micro','Micropasos (DIP)')+N('gear','Reducción',0.001)+N('dps','Velocidad °/s',0.1)+N('accel','Aceleración °/s²',0.1)+C('hold','Corriente parado (retener)')+
N('home','Final de carrera GPIO (-1 = no)')+N('homeAt','Ángulo del final °',0.1)+'<label class="f">Buscarlo hacia <select data-k="'+k('homeDir')+'" data-t="i"><option value="-1">Abajo / CCW</option><option value="1">Arriba / CW</option></select></label><label class="f">Final activo <select data-k="'+k('homeActive')+'" data-t="i"><option value="0">Bajo</option><option value="1">Alto</option></select></label>'+C('homePullup','Resistencia interna')+
'</div><h3 style="margin-top:12px">Encoder AS5600</h3><div class="fs">'+C('enc.on','Encoder')+N('enc.bus','Bus I2C')+N('enc.addr','Dirección (54 = 0x36)')+N('enc.mux','TCA9548A (-1 = no)')+N('enc.muxCh','Canal')+N('enc.cpr','Cuentas por vuelta')+'<label class="f">Sentido <select data-k="'+k('enc.sign')+'" data-t="i"><option value="1">+</option><option value="-1">−</option></select></label>'+N('enc.offset','Desfase °',0.01)+N('enc.tol','Tolerancia °',0.1)+C('enc.correct','Corregir la posición (si no, solo avisar)')+
'</div><h3 style="margin-top:12px">TMC2209 por UART</h3><div class="fs">'+C('tmc.on','TMC2209')+T('tmc.port','Puerto')+N('tmc.baud','Baudios')+N('tmc.addr','Dirección')+N('tmc.irun','Corriente marcha (0-31)')+N('tmc.ihold','Corriente parado (0-31)')+N('tmc.delay','Retardo')+N('tmc.sgthrs','StallGuard umbral')+N('tmc.tcoolthrs','TCOOLTHRS')+C('tmc.spread','SpreadCycle')+'</div>'}
$('stAz').innerHTML=stHtml('az','Acimut (motor 1)');$('stEl').innerHTML=stHtml('el','Elevación (motor 2)');$('stX').innerHTML=stHtml('x','Inclinación / cross-level (3.er eje)');
function ptCoefShow(){const p=CFG&&CFG.pointing;if(p&&$('ptCoef'))$('ptCoef').textContent='Coeficientes: IA '+p.ia+'° · CA '+p.ca+'° · NP '+p.np+'° · IE '+p.ie+'° · TF '+p.tf+'° · '+((p.points||[]).length)+' referencias'}
function bindAll(){document.querySelectorAll('[data-k]').forEach(el=>{const k=el.dataset.k,v=getK(CFG,k),lab=el.closest('.f')||el;
if(v===undefined){lab.style.display='none';return}lab.style.display='';el.classList.remove('chg');
if(el.type=='checkbox')el.checked=!!v;else if(el.dataset.t=='pw')el.value='';else if(el.dataset.t=='arr')el.value=(v||[]).join(', ');else if(el.dataset.t=='tri')el.value=v==null?'':(v?'1':'0');else if(el.dataset.t=='json')el.value=JSON.stringify(v);else el.value=v==null?'':''+v;
if(!el._b){el._b=1;const f=()=>{const nv=readEl(el);if(nv===undefined){el.classList.add('chg');el.style.borderColor='var(--red)';return}el.style.borderColor='';if(el.dataset.t=='pw'?!el.value:(JSON.stringify(nv)===JSON.stringify(getK(CFG,k)))){delete DIRTY[k];el.classList.remove('chg')}else{DIRTY[k]=nv;el.classList.add('chg')}saveState()};el.addEventListener('input',f);el.addEventListener('change',f)}});
const s=$('selHl');if(s&&CFG.hamlib){const m=+CFG.hamlib.model,d=(CFG.hamlib.device||'').trim();s.value=(m==2&&d=='127.0.0.1:4543')?'seatel':([...s.options].some(o=>o.value==''+m)?''+m:'')}
rotVis();lcdLoad();ptCoefShow()}
function saveState(){const n=Object.keys(DIRTY).length,b=$('saveBtn');b.classList.toggle('hot',n>0);b.textContent=n?'Guardar ('+n+')':'Guardar'}
window.addEventListener('beforeunload',e=>{if(Object.keys(DIRTY).length){e.preventDefault();e.returnValue=''}});
async function loadConfig(){try{CFG=await cfgGet();PI=!!CFG.hamlib;bindAll();needs()}catch(e){}}
async function cfgPut(c){const t=JSON.stringify(c),n=Math.ceil(t.length/180),L=[];for(let i=0;i<n;i++)L.push({c:'cfgset',i,n,d:t.substr(i*180,180)});const r=await api(L);return r.find(x=>x.e=='err')}
async function saveAll(){const ks=Object.keys(DIRTY);if(!ks.length){toast('No hay cambios que guardar');return}
modal('Guardando…');let c;try{c=await cfgGet()}catch(e){modal('El equipo no contesta.',true);return}
const wifiChg=ks.some(k=>k.startsWith('wifi.'));ks.forEach(k=>setK(c,k,DIRTY[k]));let e;try{e=await cfgPut(c)}catch(x){modal('El equipo no contesta.',true);return}
if(e){modal('No se ha guardado: '+e.m,true);return}DIRTY={};saveState();modal(wifiChg?'Guardado. El equipo se reinicia con la WiFi nueva: si cambia de red, ábrelo en http://'+((INFO&&INFO.wifi&&INFO.wifi.host)||'aprs-rotor.local')+' desde esa red.':'Guardado. El equipo se reinicia…');waitBack()}
async function waitBack(){const t0=Date.now();await sleep(5000);while(Date.now()-t0<120000){try{const r=await fetch('/api',{method:'POST',body:'{"c":"info"}\n'});if(r.ok){location.reload();return}}catch(e){}await sleep(2000)}modal('El equipo no contesta todavía. Recarga la página cuando vuelva (puede haber cambiado de red).',true)}
function rotVis(){if(PI){const v=$('piDrv').value;$('piHl').style.display=v=='hamlib'?'':'none';$('piStep').style.display=v=='stepper'?'':'none';return}const d=$('selDrv');if(!d)return;const v=d.value;$('rotProto').style.display=$('rotBaud').style.display=v=='1'?'':'none';$('rotSer').style.display=v=='1'?'contents':'none';['rotHost','rotPort'].forEach(i=>$(i).style.display=v=='2'?'':'none')}
function hlSel(v){const set=(id,x)=>{const e=$(id);e.value=x;e.dispatchEvent(new Event('change'))};if(v=='seatel'){set('hlModel',2);set('hlDev','127.0.0.1:4543');set('hlSpeed',9600)}else if(v)set('hlModel',v)}
// Pantalla de la placa: brillo, atenuar y tema al momento (orden "lcd"), sin reiniciar
function lcdLoad(){const l=CFG&&CFG.lcd;if(!l)return;$('lcB').value=l.bright;$('lcBv').textContent=l.bright+' %';$('lcD').value=''+l.dimS;$('lcM').value=''+(l.mode||0)}
async function lcdSend(o){const r=await cmd(Object.assign({c:'lcd'},o));if(r&&!r.find(x=>x.e=='err')&&CFG&&CFG.lcd)Object.assign(CFG.lcd,o)}
$('lcB').addEventListener('input',()=>{$('lcBv').textContent=$('lcB').value+' %'});$('lcB').addEventListener('change',()=>lcdSend({bright:+$('lcB').value}));
$('lcD').addEventListener('change',()=>lcdSend({dimS:+$('lcD').value}));$('lcM').addEventListener('change',()=>lcdSend({mode:+$('lcM').value}));
// Avanzado: el JSON entero
async function loadCfg(){try{$('cfg').value=JSON.stringify(await cfgGet(),null,1)}catch(e){}}
async function saveCfg(){let c;try{c=JSON.parse($('cfg').value)}catch(e){return alert('JSON no válido')}if(!confirm('¿Guardar la configuración y reiniciar?'))return;modal('Guardando…');const e=await cfgPut(c);if(e){modal('No se ha guardado: '+e.m,true);return}DIRTY={};saveState();modal('Guardado. El equipo se reinicia…');waitBack()}
// Actualizar el firmware desde la red (orden "fw"): buscar, instalar y seguir el progreso
const FWT={idle:'',checking:'Buscando…',uptodate:'Ya tienes la última',available:'Hay una versión nueva',downloading:'Bajando',verifying:'Comprobando…',done:'Instalada. Reiniciando…',error:'Error'};
async function fwOp(op){let r;try{r=await api([op?{c:'fw',op}:{c:'fw'}])}catch(e){return}const f=r[0]||{};
if(f.e=='err'){$('fwSt').textContent=({'busy or no network':'Ocupado o sin red de casa (modo Cliente con internet)','nothing to install':'Nada que instalar'}[f.m]||f.m);return}
$('fwSt').textContent=FWT[f.st]+(f.st=='downloading'?' '+(f.pct||0)+' %':'')+' · instalada '+f.cur+(f.new?' · publicada '+f.new:'')+(f.msg?' · '+f.msg:'');
const b=$('fwInst');b.style.display=f.st=='available'?'':'none';b.textContent='Instalar '+(f.new||'');window.FWNEW=f.new;
if(f.st=='done'){modal('Firmware '+(f.new||'')+' instalado. Reiniciando…');waitBack();return}
if(f.st=='checking'||f.st=='downloading'||f.st=='verifying')setTimeout(()=>fwOp(''),1500)}
function fwInstall(){if(confirm('¿Instalar la versión '+(window.FWNEW||'')+' y reiniciar? El rotor se para mientras se graba.'))fwOp('install')}
// Actualización (Raspberry Pi / Linux): la caja mira en GitHub y aquí se enseña; instalar lo hace su ayudante
let UPD=null,updT=null;
const UPD_ERR={'no repo':'no encuentro la carpeta del código: instala una vez a mano con install.sh','timeout':'GitHub no contesta (¿hay internet?)','not supported':'este equipo no se actualiza así'};
function updShow(d){UPD=d;$('updInst').innerHTML='Versión instalada: <b>'+(d.inst||'?')+'</b>'+(d.head?' <span class="mut">('+d.head+')</span>':'');
let t='';if(d.st=='checking')t='Mirando en GitHub…';else if(d.err)t='No se ha podido mirar: '+(UPD_ERR[d.err]||d.err);
else if(d.st=='done'){t=d.behind>0?('Hay una versión nueva: '+(d.avail||'?')+(d.avail==d.inst?' (mismo número, '+d.behind+' cambios)':'')+' · '+(d.when||'')+' · '+d.new):'Está al día.';
if(d.dirty)t+=' Hay '+d.dirty+' archivos del código cambiados a mano: la actualización puede negarse.';
if(d.t)t+=' Mirado a las '+new Date(d.t*1000).toLocaleTimeString()+'.'}
else t='Pulsa «Buscar actualización» para mirar si hay una versión nueva.';
$('updSt').textContent=t;updCtl(d);const bn=$('updBn');if(bn)bn.style.display=(d.notify&&d.behind>0&&!d.err)?'':'none';if(bn&&d.behind>0)$('updBnT').textContent='Hay una versión nueva'+(d.avail&&d.avail!=d.inst?' ('+d.avail+')':'')+'.';$('updChk').disabled=d.st=='checking';$('updNow').style.fontWeight=d.behind>0?'700':'';
clearTimeout(updT);if(d.st=='checking')updT=setTimeout(updGet,1500)}
function updCtl(d){const f=$('updFr'),o=$('updTo');if(!f.options.length)for(const x of[f,o])for(let h=0;h<24;h++)x.add(new Option((h<10?'0':'')+h+':00',h));
if(d.notify===undefined)return;$('updNt').checked=!!d.notify;$('updAu').value=d.auto?'1':'0';f.value=d.from;o.value=d.to;f.disabled=o.disabled=!d.auto}
async function updSet(){const r=await cmd({c:'update',set:{notify:$('updNt').checked,auto:$('updAu').value=='1',from:+$('updFr').value,to:+$('updTo').value}});if(r&&r[0]&&r[0].e=='upd')updShow(r[0])}
let updAsked=0;async function updGet(){try{let r=await api([{c:'update',get:true}]);if(r[0]&&r[0].e=='upd'){if(!updAsked&&r[0].st=='idle'&&r[0].notify){updAsked=1;r=await api([{c:'update',check:true}])}updShow(r[0])}}catch(e){}}
async function updCheck(){const r=await cmd({c:'update',check:true});if(r&&r[0]&&r[0].e=='upd')updShow(r[0])}
async function doUpdate(){if(!confirm('¿Actualizar el software desde GitHub y reiniciar? Tarda 1-2 minutos.'))return;$('updMsg').textContent='Actualizando…';await cmd({c:'update'});modal('Actualizando y reiniciando…');waitBack()}
// ---- Mando
function go(){const a=parseFloat($('gaz').value),e=parseFloat($('gel').value);if(isNaN(a))return;const o={c:'pos',az:a};if(!isNaN(e))o.el=e;cmd(o)}
document.querySelectorAll('[data-m]').forEach(b=>{const s=()=>cmd({c:'move',d:b.dataset.m}),t=()=>cmd({c:'stop'});
b.addEventListener('pointerdown',s);b.addEventListener('pointerup',t);b.addEventListener('pointerleave',e=>{if(e.buttons)t()})});
function cal(p){const d=parseFloat($('cdeg').value);if(isNaN(d))return alert('grados');cmd({c:'cal',axis:$('cax').value,pt:p,deg:d})}
function here(){const d=parseFloat($('cdeg').value);if(isNaN(d))return alert('grados');cmd({c:'here',axis:$('cax').value,deg:d})}
async function raw(){if(!$('pg-cal').classList.contains('on'))return;try{const r=await api([{c:'raw'}]);$('raz').textContent=r[0].az!=null?r[0].az.toFixed(0):'-';$('rel').textContent=r[0].el!=null?r[0].el.toFixed(0):'-';$('ru').textContent=r[0].unit||''}catch(e){}}
// Esfera con el estilo de sat-aprs, la app y la pantalla: graduada cada 5°, números cada 30, N roja, objetivo ámbar,
// aguja azul con contrapeso que gira por el lado corto, topes y solape sobre el borde. Del ancho de su tarjeta.
let acc=null,shown=null,raf=0;
function draw(){if(pos.az!=null){acc=acc==null?pos.az:acc+((((pos.az-acc)%360)+540)%360)-180;if(shown==null)shown=acc}if(!raf)raf=requestAnimationFrame(frame)}
function frame(){raf=0;if(acc!=null){const d=acc-shown;shown+=Math.abs(d)<.05?d:d*.12;if(Math.abs(acc-shown)>.05)raf=requestAnimationFrame(frame)}paint()}
function paint(){const c=$('cmp'),box=$('dialc');if(!box.clientWidth)return;const q=window.devicePixelRatio||1,sp=document.body.classList.contains('split')&&box.clientHeight>0,top=box.classList.contains('top');
let W=sp?Math.max(160,Math.min(box.clientWidth-16,box.clientHeight-70,900)):Math.max(220,Math.min(box.clientWidth-16,440));
const side=(box.clientWidth-W)/2,pt=top&&side<120?52:8;if(box.style.paddingTop!=pt+'px')box.style.paddingTop=pt+'px';if(sp&&pt>8)W=Math.max(160,Math.min(W,box.clientHeight-70-pt+8));
if(c.width!=Math.round(W*q)){c.width=c.height=Math.round(W*q);c.style.width=c.style.height=W+'px'}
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
// viento: triangulo en el borde que apunta hacia dentro (de donde viene), R real en azul y A aparente en naranja, con su letra dentro
const WN=(a,col,lab)=>{T([P(a,84),P(a,107,-10),P(a,107,10)],col,'#060b14',1);const[px,py]=P(a,100.5);x.font=`800 ${9*s}px sans-serif`;x.fillStyle='#060b14';x.fillText(lab,px,py)};
if(mot.twd!=null)WN(mot.twd,'#4DA3FF','R');if(mot.awd!=null)WN(mot.awd,'#FF9F43','A');
if(mot.h!=null){const h=mot.h,c=mot.old?'#64748b':'#A7F3D0';x.globalAlpha=.5;L(h,48,16,1,c);x.globalAlpha=1;T([P(h,60),P(h,48,-6),P(h,48,6)],null,c,1.5)}
if(pos.taz!=null){const t=pos.taz%360;L(t,14,88,1.5,'#fbbf24',[3,5]);T([P(t,91),P(t,105,-7),P(t,105,7)],'#fbbf24','#060b14',1)}
if(shown!=null){const a=shown;T([P(a,0,-5),P(a,-34),P(a,0,5)],'#475569');
const[l0,r0]=[P(a,0,-7),P(a,0,7)],gr=x.createLinearGradient(...l0,...r0);gr.addColorStop(0,'#7dd3fc');gr.addColorStop(.5,'#38bdf8');gr.addColorStop(1,'#0284c7');
T([l0,P(a,86),r0],gr,'#e0f2fe',.6);x.globalAlpha=.6;L(a,6,80,.8,'#e0f2fe');x.globalAlpha=1}
x.fillStyle='#0f172a';x.beginPath();x.arc(C,C,9*s,0,7);x.fill();x.strokeStyle='#7dd3fc';x.lineWidth=2*s;x.stroke();x.fillStyle='#7dd3fc';x.beginPath();x.arc(C,C,3*s,0,7);x.fill()}
window.addEventListener('resize',()=>paint());
// En movimiento: rumbo (proa) y velocidad en las esquinas de arriba de la esfera; viento real (R) y aparente (A) como en la rosa del plotter
let mot={h:null,old:false,twd:null,awd:null};
function motionSet(H,W){const hv=H&&H.v!=null?H.v:null;mot.h=hv;mot.old=!!(H&&H.old);
$('hdgbox').style.display=hv!=null?'':'none';if(hv!=null){$('hdgv').textContent=hv.toFixed(1);$('hdgbox').classList.toggle('old',mot.old)}
const sg=H&&H.sog!=null?H.sog:null;$('sogbox').style.display=sg!=null?'':'none';
if(sg!=null){const u=unitPref();$('sogv').textContent=(u=='metric'?sg*1.852:u=='imperial'?sg*1.15078:sg).toFixed(1);$('sogu').textContent=u=='metric'?'km/h':u=='imperial'?'mph':'kn'}
mot.twd=W&&W.wd!=null&&W.wd>=0?W.wd:null;mot.awd=W&&W.awa!=null&&hv!=null?(((hv+W.awa)%360)+360)%360:null;
$('dialc').classList.toggle('top',hv!=null||sg!=null)}
const TRN={hab:'Globo',aprs:'APRS',ais:'AIS',adsb:'ADS-B',sun:'Sol',moon:'Luna',p2p:'Estación (P2P)',sat:'SAT',radec:'H1',app:'App',ibp:'IBP'};
async function poll(){try{const r=await api([{c:'get'}]);pos=r[0];$('az').textContent=pos.az.toFixed(2);
const hasEl=pos.el!=null;if(hasEl)$('el').textContent=pos.el.toFixed(2);$('elbox').style.display=hasEl?'':'none';document.querySelectorAll('.elb').forEach(e=>e.style.visibility=hasEl?'':'hidden');
const T=pos.trk;
let st=pos.f!='OK'?'<span class="bad bold">'+sEsc(pos.f)+'</span>':(pos.mv?'Moviendo'+(pos.taz!=null?' a '+pos.taz.toFixed(1)+'°':''):(T?(T.below?'Esperando (bajo el horizonte)':'Siguiendo'):'Parado'));
if(pos.maz!=null&&pos.maz>=360)st+=' · solape';if(pos.wind&&pos.wind.ws!=null)st+='<br><span class="mut">Viento '+pos.wind.ws+(pos.wind.wg!=null?'/'+pos.wind.wg:'')+' m/s'+(pos.wind.bf!=null?' F'+pos.wind.bf:'')+(pos.wind.lk?' (aparcado)':'')+'</span>';$('st').innerHTML=st;
$('ctlSum').textContent=T?(T.n||T.name||TRN[T.t]||T.t):'';if(T){$('trkName').textContent=T.t=='sat'||T.t=='radec'||T.t=='app'?(T.name||TRN[T.t]):(T.t=='ibp'||T.t=='hab'||T.t=='aprs'?(T.n||TRN[T.t]):T.t=='ais'||T.t=='adsb'?(T.name||T.n||TRN[T.t]):(TRN[T.t]||T.t));$('trkAz').textContent=T.az!=null?T.az.toFixed(2):'--';$('trkEl').textContent=T.el!=null?T.el.toFixed(2):'--';
let ex=T.t=='radec'&&T.ra!=null?'RA '+T.ra+'° Dec '+T.dec+'°':(T.km!=null?fmtDist(T.km):'');if(T.t=='ibp')ex=T.wait?'sintoniza una frecuencia IBP':[T.band,T.loc,T.km!=null?fmtDist(T.km):'',T.left!=null?T.left+' s':'',T.lp?'camino largo':''].filter(Boolean).join(' · ');
if(T.t=='aprs'||T.t=='ais'||T.t=='adsb')ex=T.wait=='fix'?'esperando su posición':[T.t=='ais'&&T.n!=T.name?'MMSI '+T.n:'',T.t=='adsb'&&T.name?T.n:'',T.alt!=null&&T.t!='ais'?fmtAlt(T.alt):'',T.km!=null?fmtDist(T.km):'',T.age!=null?'hace '+T.age+' s':'',T.wait=='old'?'posición vieja':''].filter(Boolean).join(' · ');
if(T.t=='hab')ex=T.wait=='fix'?'esperando su baliza':[T.alt!=null?fmtAlt(T.alt):'',T.vr!=null?(T.vr>=0?'+':'')+T.vr+' m/s':'',T.km!=null?fmtDist(T.km):'',T.age!=null?'hace '+T.age+' s':'',T.wait=='old'?'baliza vieja':''].filter(Boolean).join(' · ');
if(T.t=='sat')ex+=(T.maxel!=null?' · máx '+T.maxel+'°':'')+(T.los?' · LOS '+T.los:'');$('trkInfo').textContent=ex;}
else{$('trkName').textContent='--';$('trkAz').textContent='--';$('trkEl').textContent='--';$('trkInfo').textContent=pos.taz!=null?'→ '+pos.taz.toFixed(1)+'°'+(pos.tel!=null?' / '+pos.tel.toFixed(1)+'°':''):''}
window.ibpOn=!!(T&&T.t=='ibp');if(window.ibpOn)$('ibpst').textContent=T.wait?'Sintoniza una frecuencia IBP':(T.n+' · '+(T.band||'')+' · '+T.az+'°'+(T.left!=null?' · '+T.left+' s':'')+(T.lp?' · largo':''));
$('aprs').textContent=pos.aprs?('APRS: '+pos.aprs):'';
const H=pos.hdg;motionSet(H,pos.wind);$('hdgInfo').innerHTML=H&&H.v!=null?'Rumbo '+H.v.toFixed(1)+'°'+(H.dec!=null?' · decl '+(H.dec>=0?'+':'')+H.dec+'°':'')+(H.on?' · <span class="okc">acimut verdadero</span>':'')+(H.old?' · <span class="bad">rumbo viejo</span>':''):'';
const GY=pos.gyro;$('gyInfo').innerHTML=GY?'Giroscopios: '+(GY.hd!=null?'rumbo '+GY.hd.toFixed(1)+'° · giro '+(GY.rot>=0?'+':'')+GY.rot.toFixed(1)+'°/s':'sin base')+(GY.az!=null?' · antena '+GY.az.toFixed(1)+'°':'')+(GY.err!=null?' (error '+GY.err.toFixed(1)+'°)':'')+(GY.push?' · '+GY.push+' empujes':'')+(GY.slip?' · <span class="bad">el viento gira la antena (SLIP)</span>':''):'';
const AT=pos.att;$('attInfo').innerHTML=AT&&AT.r!=null?'Escora '+AT.r.toFixed(1)+'° · cabeceo '+AT.p.toFixed(1)+'°'+(AT.y?' · giro '+AT.y.toFixed(1)+'°':'')+(AT.lvl?' · <span class="okc">nivelando</span>':''):'';
if(pos.peak){const pk=pos.peak;$('ptOut').textContent=pk.running?('auto-pico… '+(pk.n||0)+' lecturas'):(pk.done?('pico: Δaz '+(pk.daz!=null?pk.daz:'?')+'° Δel '+(pk['del']!=null?pk['del']:'?')+'°'+(pk.err?' ('+pk.err+')':'')):'')}
if(pos.drift){const dp=pos.drift;$('drOut').textContent=dp.running?('barrido '+(dp.i||0)+'/'+(dp.n||0)+(dp.dec!=null?' · dec '+dp.dec+'°':'')):(dp.done?('terminado'+(dp.err?' ('+dp.err+')':'')):'')}
draw()}catch(e){$('st').textContent='Sin conexión'}}
// ---- Información (como ⚙ > Información de la pantalla)
function fmtUp(s){if(s==null)return'';const d=Math.floor(s/86400),h=Math.floor(s%86400/3600),m=Math.floor(s%3600/60);return (d?d+'d ':'')+h+'h '+m+'m'}
async function info(){try{const r=await api([{c:'info'}]);const i=r[0];INFO=i;lim=i.lim||lim;$('ver').textContent=i.ver;$('buildInfo').textContent='Rotor '+i.ver+' · '+i.board+' ('+i.chip+')';$('hdr').textContent=i.name+' · '+i.call;
if(i.board=='raspberrypi')PI=true;needs();
{const a=[];if(i.ais)a.push('AIS '+(i.ais.host?(i.ais.up?'● ':'○ ')+i.ais.host:'')+(i.ais.udp?' UDP '+i.ais.udp:'')+' · '+i.ais.lines+' líneas');if(i.adsb)a.push('ADS-B '+(i.adsb.up?'● ':'○ ')+i.adsb.host+' · '+i.adsb.lines+' líneas');$('trfSt').textContent=a.length?'Estado: '+a.join(' · '):''}
const g=i.gps;if(g&&((i.caps&&i.caps.gps)||g.lines!=null)){$('gpsc').style.display='';let ok,st;if(g.fix!=null){ok=g.fix>=2;st='● '+(g.fix>=3?'3D':g.fix>=2?'2D':'sin fix')+(g.pps?' · PPS':'')+' · '+(g.sats!=null?g.sats:'?')+' sat'}else{ok=g.lat!=null;st='● u-blox'+(g.lat!=null?'':' · sin posición')}
$('gstat').className='mut '+(ok?'okc':'bad');$('gstat').textContent=st+(g.held?' · fijo':'');if(g.lat!=null){$('gpos').innerHTML=fmtLL(g.lat,g.lon);$('gmeta').innerHTML=(g.alt!=null?fmtAlt(g.alt)+' · ':'')+'<span style="color:var(--acc)">'+loc6(g.lat,g.lon)+'</span>';TEMA.pos(g.lat,g.lon)}else{$('gpos').textContent='sin posición';$('gmeta').textContent=''}}else $('gpsc').style.display='none';
if(i.caps&&i.caps.cat&&!cat)catInit();hatRender(i.hat);if($('pg-info').classList.contains('on'))infoRender();if($('pg-con').classList.contains('on'))netRender()}catch(e){}}
function netRender(){const i=INFO;if(!i)return;const w=i.wifi,R=[];const add=(k,v)=>{if(v!=null&&v!=='')R.push([k,v])};
if(w){const M={sta:'En la red de casa',ap:'Punto de acceso','sta+ap':'Red de casa + punto de acceso',connecting:'Conectando…',off:'WiFi apagada'};add('Modo',(M[w.mode]||w.mode)+(w.rescue?' <span class="bad">(rescate: no encuentra la red)</span>':''));
if(w.ssid)add('Red',sEsc(w.ssid)+(w.rssi!=null?' · '+w.rssi+' dBm':''));if(w.ip)add('IP','<a href="http://'+w.ip+'/">'+w.ip+'</a>');add('Nombre','<a href="http://'+w.host+'/">'+w.host+'</a>');if(w.ap)add('Punto de acceso',sEsc(w.ap)+' · '+w.apIp);$('hostL').textContent=w.host}else add('IP',i.ip);
add('rotctld',i.rotctld||'apagado');$('netKv').innerHTML=R.map(([k,v])=>'<div class="k">'+k+'</div><div>'+v+'</div>').join('')}
async function scan(){$('scanSt').textContent='Buscando…';try{const r=await fetch('/scan');const L=await r.json();L.sort((a,b)=>b.rssi-a.rssi);$('scanSt').textContent=L.length+' redes';$('scanL').innerHTML=L.map((n,i)=>'<button style="margin:3px" onclick="pickNet('+i+')">'+sEsc(n.ssid||'(oculta)')+' <span class="mut">'+n.rssi+' dBm'+(n.open?' · abierta':'')+'</span></button>').join('');window.NETS=L}catch(e){$('scanSt').textContent='No se pudo buscar'}}
function pickNet(i){const n=window.NETS[i];if(!n)return;const e=document.querySelector('[data-k="wifi.ssid"]');e.value=n.ssid;e.dispatchEvent(new Event('change'));const m=document.querySelector('[data-k="wifi.mode"]');if(m.value=='2'||m.value=='0'){m.value='1';m.dispatchEvent(new Event('change'))}document.querySelector('[data-k="wifi.pass"]').focus();toast('Escribe la contraseña y pulsa Guardar')}
function infoRender(){const i=INFO;if(!i)return;const R=[];const add=(k,v)=>{if(v!=null&&v!=='')R.push([k,v])};
add('Nombre',i.name);add('Indicativo',i.call);add('Placa',i.board);add('Chip',i.chip);add('Mando',i.drv);if(i.hamlib)add('Hamlib',i.hamlib);
add('IP',i.ip);if(i.wifi)add('Nombre en red','<a href="http://'+i.wifi.host+'/">'+i.wifi.host+'</a>');add('rotctld',i.rotctld||'apagado');add('JSON (app)',CFG&&CFG.net?CFG.net.apiPort:'');if(i.caps&&i.caps.cat)add('rigctld',i.rigctld||'apagado');
const c=i.caps||{};add('Bluetooth',[c.ble?'BLE':'',c.spp?'SPP':''].filter(Boolean).join(' + ')||'apagado');add('Encendido',fmtUp(i.up));
if(i.clock)add('Reloj',(i.clock.src||'')+(i.clock.age!=null?' hace '+Math.round(i.clock.age/60)+' min':'')+(i.clock.ntp?' · '+i.clock.ntp:'')+(i.clock.rtc?(' · RTC '+(i.clock.rtc.ok?'al día':'sin hora')):''));
if(i.sd&&$('sdInfo'))$('sdInfo').innerHTML=i.sd.on?(i.sd.ok?(i.sd.freeMB+' MB libres · '+i.sd.lines+' líneas hoy'):'Sin tarjeta'):'Registro apagado';
if(i.sd&&i.sd.on)add('microSD',i.sd.ok?(i.sd.freeMB+' MB libres · '+i.sd.lines+' líneas · <a href="/sd" target="_blank">registro</a>'):'sin tarjeta');
const b=i.box||{};if(b.bat)add('Batería',(b.bat.pct!=null?b.bat.pct+' % · ':'')+(b.bat.mv/1000).toFixed(2)+' V'+(b.bat.chg?' · carga':''));if(b.temp!=null)add('Caja',b.temp+' °C'+(b.rh!=null?' · '+b.rh+' %':''));
if(b.imu)add('Inclinación',b.imu.roll+'° / '+b.imu.pitch+'°'+(b.imu.el!=null?' · el '+b.imu.el+'°':''));
if(i.can)add('CAN',(i.can.state||'')+' · '+(i.can.kbps||'')+' kbps · '+(i.can.frames||0)+' tramas');
if(i.lan)add('Red local',(i.lan.tcp?'TCP ok':'TCP —')+' · '+(i.lan.lines||0)+' líneas');
if(i.tasks)for(const[k,v]of Object.entries(i.tasks))add('<span style="color:var(--warn,#ffb347)">⚠ Tarea '+sEsc(k)+'</span>',sEsc(v.err)+' · '+v.n+(v.n==1?' fallo':' fallos')+' · último '+new Date(v.t*1000).toLocaleTimeString()+' · se relanza sola');
if(i.lim)add('Rango','AZ '+i.lim.minAz+'–'+i.lim.maxAz+'° · EL '+i.lim.minEl+'–'+i.lim.maxEl+'°');if(i.heap)add('Memoria libre',Math.round(i.heap/1024)+' KB');
$('infoKv').innerHTML=R.map(([k,v])=>'<div class="k">'+k+'</div><div>'+v+'</div>').join('')}
// ---- Antena de la Raspberry: perfiles, calibracion, Inmarsat, modelo de apuntado, StallGuard
async function antLoad(){try{const r=await api([{c:'antennas'}]);const L=(r[0]&&r[0].list)||[];$('selAnt').innerHTML=L.length?L.map(a=>'<option value="'+sEsc(a.name)+'">'+sEsc(a.title||a.name)+'</option>').join(''):'<option value="">(sin antenas / no es paso a paso)</option>'}catch(e){}if(CFG&&CFG.inmarsat&&$('inmLon').value==='')$('inmLon').value=CFG.inmarsat.lon;ptInfo()}
function antApply(v){if(v&&confirm('¿Cargar la antena «'+v+'» y reiniciar el equipo?')){cmd({c:'antenna',name:v});modal('Reiniciando…');waitBack()}}
async function ptAdd(){const r=await api([{c:'pointadd',target:$('ptRef').value}]);const o=r[0]||{};$('ptOut').textContent=o.e!='err'?'referencias: '+o.n:'Error: '+({'no position':'sin posición GPS'}[o.m]||o.m||'?');ptInfo()}
async function ptFit(){const r=await api([{c:'pointfit'}]);const o=r[0]||{};$('ptOut').textContent=o.e!='err'?'ajustado · '+o.n+' ref · RMS '+o.rms+'°':'Error: '+({'no points':'no hay referencias'}[o.m]||o.m||'?');ptInfo()}
function ptClear(){cmd({c:'pointclear'});setTimeout(ptInfo,200)}
function ptEnable(on){cmd({c:'pointset',on:on})}
async function ptInfo(){try{const r=await api([{c:'pointinfo'}]);$('ptOn').checked=!!(r[0]||{}).on}catch(e){}}
async function pkRun(on){const r=await api([{c:'peak',on:on}]);const o=r[0]||{};$('ptOut').textContent=o.e=='err'?'Error: '+o.m:(on?'auto-pico en marcha…':'parado')}
async function sgRead(){const r=await api([{c:'sg'}]);const o=r[0]||{};const ks=Object.keys(o).filter(k=>k!='e'&&k!='c');$('sgOut').textContent=ks.length?ks.map(k=>k.toUpperCase()+': '+o[k]).join(' · '):'sin TMC2209'}
async function inmPoint(fix){const o2={c:'inmarsat',fix:!!fix};const lon=parseFloat($('inmLon').value);if(!isNaN(lon))o2.lon=lon;const r=await api([o2]);const o=r[0]||{};if(o.az!=null&&o.e!='err')$('inmOut').innerHTML='AZ '+o.az+'° · EL '+o.el+'° · '+o.km+' km'+(fix?' · <span class="okc">cero fijado</span>':' · apuntando');else $('inmOut').textContent='Error: '+({'no position':'sin posición GPS','below horizon':'bajo el horizonte','only direct drive':'solo con motores paso a paso'}[o.m]||o.m||'?')}
async function calMark(){const r=await api([{c:'calstep',axis:$('calAx').value,mark:true}]);const o=r[0]||{};$('calOut').textContent=o.e=='ok'?'Punto A marcado. Mueve el eje y escribe los grados girados.':'Error: '+(o.m||'?')}
async function calGain(apply){const deg=parseFloat($('calDeg').value);if(isNaN(deg)||!deg)return alert('grados A→B');const r=await api([{c:'calstep',axis:$('calAx').value,deg:deg,apply:!!apply}]);const o=r[0]||{};if(o.e=='ok')$('calOut').innerHTML='gear real ≈ <b>'+o.gear+'</b> ('+o.spd+' pasos/°)'+(apply?' · aplicado, reiniciando…':' <button onclick="calGain(true)">Aplicar</button>');else $('calOut').textContent='Error: '+(o.m=='mark first'?'marca antes el punto A':(o.m||'?'))}
function hatRender(h){const e=$('hatInfo');if(!h){e.style.display='none';return}let s='<b>Waveshare Stepper Motor HAT.</b> ';if(h.dips&&h.dips.software)s+='Micropasos por software: suelda las 6 resistencias de 0 Ω y pon los 6 DIP a ON.';else if(h.dips){const P=[];['az','el'].forEach(ax=>{const a=h.dips[ax];if(!a)return;const d=a.dip;P.push((ax=='az'?'acimut':'elevación')+' ('+Object.keys(d).sort().map(k=>k+(d[k]?' ON':' OFF')).join(' · ')+', '+(a.micro==1?'paso completo':'1/'+a.micro)+')')});s+='DIP: '+P.join(' — ')+'.'}s+='<br>Alimentación: '+sEsc(h.supply)+'. Corriente: '+sEsc(h.current)+'.';e.innerHTML=s;e.style.display=''}
function fold(id,set){const c=$(id);const shut=set!=null?set:!c.classList.contains('shut');c.classList.toggle('shut',shut);c.querySelector('.farr').textContent=shut?'▸':'▾';if(id=='ctlc'&&shut&&OBJK)objClose();if(set==null)try{localStorage.setItem('shut_'+id,shut?'1':'')}catch(e){}}
setTimeout(()=>{for(const id of ['gotoc','ctlc'])try{if(localStorage.getItem('shut_'+id))fold(id,true)}catch(e){}},0);
let OBJK=null,OBJTM=null;const OBJN={aprs:'Estaciones APRS',ais:'Barcos (AIS)',adsb:'Aviones (ADS-B)'};
function objOpen(k){if(OBJK==k&&$('objp').style.display==''){objClose();return}OBJK=k;$('objp').style.display='';$('habp').style.display='none';$('objT').textContent=OBJN[k];$('objFi').style.display=k=='aprs'&&INFO&&INFO.caps&&INFO.caps.aprsfi?'':'none';$('objL').innerHTML='';objLoad();clearInterval(OBJTM);OBJTM=setInterval(objLoad,5000)}
function objClose(){$('objp').style.display='none';clearInterval(OBJTM);OBJTM=null;OBJK=null}
function objAge(s){return s<60?s+' s':s<3600?Math.round(s/60)+' min':Math.round(s/3600)+' h'}
async function objLoad(){if(!OBJK)return;const k=OBJK;let r;try{r=await api([{c:'objlist',k:k}])}catch(e){return}const o=r&&r[0];if(!o||o.e!='objlist'||k!=OBJK)return;
const T=pos.trk,cur=T&&T.t==k?(T.n||'').toUpperCase():'';
if(!o.rows.length){$('objL').innerHTML='';$('objN').textContent=k=='aprs'?'Sin estaciones todavía: llegan por la radio LoRa, el TNC, la app o aprs.fi.':k=='ais'?'Sin barcos: configura el receptor AIS en Red local (AIS-catcher, AISHub…).':'Sin aviones: configura el receptor ADS-B en Red local (fr24feed, dump1090…).';return}
let h='<table><tr><th>'+(k=='ais'?'Barco':k=='adsb'?'Vuelo':'Indicativo')+'</th><th>Dist.</th><th>Az / El</th>'+(k!='ais'?'<th>Alt.</th>':'')+'<th>Hace</th></tr>';
for(const x of o.rows){const on=cur&&(cur==x[0].toUpperCase()||cur==(x[1]||'').toUpperCase());const nm=k!='aprs'&&x[1]?sEsc(x[1]):sEsc(x[0]);
h+='<tr class="o'+(on?' on':'')+'" data-id="'+sEsc(x[0])+'" title="'+sEsc(x[0]+(x[1]?' · '+x[1]:''))+'"><td class="n">'+nm+(x[10]=='aprs.fi'?' <span class="mut">·fi</span>':'')+'</td><td>'+(x[6]!=null?fmtDist(x[6]):'--')+'</td><td>'+(x[7]!=null?x[7].toFixed(0)+'° / '+x[8].toFixed(0)+'°':'--')+'</td>'+(k!='ais'?'<td>'+(x[4]!=null?fmtAlt(x[4]):'')+'</td>':'')+'<td>'+objAge(x[5])+'</td></tr>'}
$('objL').innerHTML=h+'</table>';$('objN').textContent=(o.pos?'Por distancia desde la estación.':'Sin posición de la estación: por antigüedad.')+' Toca una para seguirla.';
$('objL').querySelectorAll('tr.o').forEach(tr=>tr.onclick=()=>objGo(tr.dataset.id))}
async function objGo(id){const r=await cmd({c:'track',t:OBJK,id:id});if(r&&!r.find(x=>x.e=='err')){toast('Siguiendo '+id);setTimeout(objLoad,600)}}
async function objFind(){const q=$('objQ').value.trim();if(!q)return;const r=await cmd({c:'aprsfi',q:q});if(r&&!r.find(x=>x.e=='err')){$('objN').textContent='Buscando en aprs.fi…';setTimeout(objLoad,2500);setTimeout(objLoad,6000)}}
function habToggle(){if(OBJK)objClose();const p=$('habp');p.style.display=p.style.display=='none'?'':'none';if(CFG&&CFG.hab&&!$('habCall').value)$('habCall').value=CFG.hab.call||''}
function habGo(){const o={c:'track',t:'hab'},v=$('habCall').value.trim().toUpperCase();if(v)o.call=v;cmd(o)}
function h1Toggle(){const p=$('h1p');p.style.display=p.style.display=='none'?'':'none'}
function h1Pre(){const v=$('h1pre').value;if(!v)return;const k=v.charAt(0),xy=v.slice(1).split(',');if(k=='g'){$('h1l').value=xy[0];$('h1b').value=xy[1];$('h1ra').value='';$('h1dec').value=''}else{$('h1ra').value=xy[0];$('h1dec').value=xy[1];$('h1l').value='';$('h1b').value=''}}
function h1Track(){const o={c:'track',t:'radec'},ra=parseFloat($('h1ra').value),dec=parseFloat($('h1dec').value),l=parseFloat($('h1l').value),b=parseFloat($('h1b').value);if(!isNaN(l)&&!isNaN(b)){o.l=l;o.b=b;o.name='l'+l+' b'+b}else if(!isNaN(ra)&&!isNaN(dec)){o.ra=ra;o.dec=dec;o.name='RA'+ra.toFixed(1)}else return alert('Escribe RA/Dec o l/b');cmd(o)}
async function drRun(on){const r=await api([{c:'drift',on:on}]);const o=r[0]||{};$('drOut').textContent=o.e=='err'?'Error: '+({'no position':'sin posición GPS','nothing above horizon':'nada sobre el horizonte'}[o.m]||o.m):(on?'barrido en marcha…':'parado')}
// ---- Satelites (Raspberry Pi)
let SATS=[],SATF=[],SATGROUPS=[],SATGRP='',SATACT=false;
function satHM(ts){const d=new Date(ts*1000);return z2(d.getUTCHours())+':'+z2(d.getUTCMinutes())+'Z'}
function satPick(){SATGRP='';SATACT=false;$('satSearch').value='';$('satModal').style.display='flex';satLoad()}
function satClose(){$('satModal').style.display='none'}
async function satLoad(){try{const o=(await api([{c:'sats',grp:SATGRP||undefined,act:SATACT}]))[0]||{};SATS=o.list||[];if(o.groups)SATGROUPS=o.groups;satMeta(o);satChips(o);satRender()}catch(e){$('satList').innerHTML='<p class="bad" style="padding:12px">Satélites no disponibles.</p>'}}
function satMeta(o){const m=$('satMeta');if(o.haspos===false){m.innerHTML='<span class="bad">sin posición propia</span>';return}const age=o.updated?Math.round((Date.now()/1000-o.updated)/3600):null;m.textContent=(o.n||0)+' sat · TLE '+(o.updated?'hace '+age+' h':'sin descargar')+(o.amsat?' · '+(o.nactive||0)+' activos':'')}
function chip(t,on,js){return '<span onclick="'+js+'" style="cursor:pointer;font-size:12px;border-radius:20px;padding:4px 11px;'+(on?'color:#fff;background:var(--acc)':'color:var(--fg);background:var(--btn)')+'">'+t+'</span>'}
function satChips(o){let h=chip('Todos',SATGRP===''&&!SATACT,"satCat('')");SATGROUPS.forEach(g=>h+=chip(sEsc(g[1]),SATGRP===g[0],"satCat('"+g[0]+"')"));if(o.amsat!==false)h+=chip('Activos',SATACT,'satAct()');$('satChips').innerHTML=h}
function satCat(g){SATGRP=SATGRP===g?'':g;satLoad()}function satAct(){SATACT=!SATACT;satLoad()}
function satRender(){const q=($('satSearch').value||'').toUpperCase();SATF=SATS.filter(s=>s.name.toUpperCase().indexOf(q)>=0);$('satList').innerHTML=SATF.map((s,i)=>'<div onclick="satSel('+i+')" style="display:flex;justify-content:space-between;gap:10px;padding:9px 8px;border-top:1px solid var(--bd);cursor:pointer"><span>'+(s.act?'<span class="okc">● </span>':'')+sEsc(s.name)+'</span><span class="mut">'+(s.up?'<span class="okc">ahora</span>':(s.aos?satHM(s.aos):'—'))+(s.maxel!=null?' · máx '+s.maxel+'°':'')+'</span></div>').join('')||'<p class="mut" style="padding:12px">Sin satélites.</p>'}
async function satSel(i){const s=SATF[i];if(!s)return;satClose();await cmd({c:'track',t:'sat',id:s.name});poll()}
async function satUpdate(){$('satMeta').textContent='Actualizando TLE…';await cmd({c:'tle'});setTimeout(satLoad,5000)}
// ---- CAT: emisora, bandas, memorias, barrido de señal e IBP
const SMC=['#4FC3E0','#52D4C0','#5BDFA0','#72E688','#96EA74','#D4E650','#F2DE3E','#FFCF33','#FF9A2E','#FF5A3C','#FF4636','#FF3A33','#FF3030','#FF2A2A','#FF2424'];
function smSet(v,sfx){sfx=sfx||'';const A=$('smA'+sfx),B=$('smB'+sfx);if(!A.children.length){for(let i=0;i<15;i++){const e=document.createElement('i');e.style.background=SMC[i];(i<9?A:B).appendChild(e)}}
const lit=v<0?0:Math.min(15,v);[...A.children,...B.children].forEach((e,i)=>e.style.opacity=i<lit?1:.15);const t=$('csm'+sfx);t.textContent=v<0?'S—':(v<=9?'S'+v:'S9+'+(lit-9)*10);t.style.color=lit?SMC[lit-1]:'#4A5D70'}
let cat=null,mems=null,swd=null;const MODES=[['LSB','LSB'],['USB','USB'],['CW','CW'],['CW-R','CWR'],['AM','AM'],['SAM','AMS'],['DSB','DSB'],['FM','FM'],['WFM','WFM'],['RTTY','RTTY'],['RTTY-R','RTTYR'],['DIG','PKTUSB'],['DIG-L','PKTLSB'],['DIG-FM','PKTFM']];const BWS=[200,300,500,1200,1800,2400,2700,3000,3200,6000,8000,10000,12500,15000,25000,50000,200000];
const fq=f=>String(Math.round(f||0)).replace(/\B(?=(\d{3})+(?!\d))/g,'.');
function catInit(){cat={};$('pcat').style.display='';$('pcmodes').innerHTML=MODES.map(([l,m])=>`<button data-cm="${m}" onclick="cmd({c:'catset',m:'${m}'})">${l}</button>`).join('');$('cmodes').innerHTML=MODES.map(([l,m])=>`<button data-cm="${m}" onclick="cmd({c:'catset',m:'${m}'})">${l}</button>`).join('');
const p=$('cptt');p.addEventListener('pointerdown',()=>cmd({c:'catset',ptt:true}));p.addEventListener('pointerup',()=>cmd({c:'catset',ptt:false}));p.addEventListener('pointerleave',e=>{if(e.buttons)cmd({c:'catset',ptt:false})});
catPoll();setInterval(catPoll,1000);memLoad();swPoll();setInterval(()=>{if(!swd||swd.run)swPoll()},2000)}
// Descodificador (caja en Raspberry / Linux): orden dec; el texto nuevo desde decSeq y las filas de la cascada desde decWs
let decSt={},decSeq=-1,decWs=-1,decBusy=false;const DEC_BINS=192;
function decModeFor(m){return m=='CW'||m=='CWR'?'cw':m=='RTTY'||m=='RTTYR'?'rtty':null}
async function decSet(o){const r=await cmd(Object.assign({c:'dec',since:decSeq,ws:decWs},o));if(r&&r[0]&&r[0].e=='dec')decShow(r[0])}
function decToggle(){const on=!decSt.on,o={on:on};if(on){const m=decModeFor(cat&&cat.m);if(m&&m!=decSt.mode)o.mode=m}decSet(o)}
function decClick(ev){const c=$('decw'),b=c.getBoundingClientRect(),hz=Math.round((ev.clientX-b.left)/b.width*DEC_BINS*8000/512);if(hz>=100&&hz<=3800)decSet({hz:hz})}
function decShow(d){decSt=d;$('decb').textContent=d.on?'Apagar':'Encender';if(document.activeElement!=$('decm'))$('decm').value=d.mode;$('decr').style.display=d.mode=='rtty'?'':'none';$('decr').style.outline=d.rev?'2px solid var(--sel)':'';
$('decs').textContent=d.on?' tono '+Math.round(d.hz)+' Hz · calidad '+Math.round(d.q*100)+' %'+(d.wpm?' · '+d.wpm+' ppm':'')+(cat&&cat.au&&!cat.au.rx?' · sin sonido del receptor':''):'';
const t=$('dect');if(d.all)t.textContent=d.t;else if(d.t){const abajo=t.scrollTop+t.clientHeight>=t.scrollHeight-8;t.textContent=(t.textContent+d.t).slice(-4000);if(abajo)t.scrollTop=t.scrollHeight}if(d.all)t.scrollTop=t.scrollHeight;decSeq=d.seq;
if(d.wf&&d.wf.length)decWf(d.wf);decWs=d.ws;decMark()}
function decWf(rows){const c=$('decw'),g=c.getContext('2d'),W=c.width,H=c.height,n=rows.length,px=2;g.drawImage(c,0,0,W,H-n*px,0,n*px,W,H-n*px);
rows.slice().reverse().forEach((b64,i)=>{const r=atob(b64),im=g.createImageData(W,px);for(let x=0;x<W;x++){const v=r.charCodeAt(Math.floor(x*DEC_BINS/W)),k=Math.max(0,Math.min(1,(v-70)/150)),R=Math.round(255*Math.min(1,k*2.2-0.9)),G=Math.round(255*Math.min(1,Math.max(0,k*1.8-0.25))),B=Math.round(255*Math.max(0.08,Math.min(1,k*3)*(1-k*0.7)));
for(let y=0;y<px;y++){const o=(y*W+x)*4;im.data[o]=Math.max(0,R);im.data[o+1]=G;im.data[o+2]=B;im.data[o+3]=255}}g.putImageData(im,0,i*px)})}
function decMark(){const c=$('decw'),g=c.getContext('2d');if(!decSt.hz)return;const x=decSt.hz*512/8000*c.width/DEC_BINS;g.fillStyle='#FFB347';g.fillRect(Math.round(x),0,1,3)}
async function decPoll(){if(!cat||cat.dc===undefined||decBusy)return;decBusy=true;try{const r=await api([{c:'dec',since:decSeq,ws:decWs}]);if(r[0]&&r[0].e=='dec')decShow(r[0])}catch(e){}decBusy=false}
setInterval(()=>{if(cat&&cat.dc!==undefined&&(decSt.on||decSeq<0))decPoll()},500);

// Balizas (caja en Raspberry / Linux): FT8, FT4, WSPR, FST4W y las de CW; la lista la lleva la caja y aquí se piden las nuevas
let bcnSt={},bcnRows=[],bcnLast=0,bcnBusy=false;
function bcnEsc(t){return String(t==null?'':t).replace(/[&<>"]/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;'}[c]))}
const BCN_ST={recording:'grabando la ranura','no program':'falta el descodificador de este modo (se compila al instalar)','no clock':'este equipo no tiene la hora puesta',busy:'ya hay demasiados usando el sonido'};
function bcnShow(d){bcnSt=d;$('bcnb').textContent=d.on?'Apagar':'Encender';if(document.activeElement!=$('bcnm'))$('bcnm').value=d.mode;
[...$('bcnm').options].forEach(o=>{o.textContent=o.textContent.replace(' (sin instalar)','')+(d.avail&&d.avail[o.value]===false?' (sin instalar)':'')});
if(d.last<bcnLast){bcnRows=[];bcnLast=0}if(d.rows&&d.rows.length){bcnRows=bcnRows.concat(d.rows).slice(-200)}bcnLast=d.last;
let t='';if(d.on){t=' '+(BCN_ST[d.st]||d.st||'esperando sonido');if(d.st=='recording')t+=' · quedan '+d.left+' s';t+=' · '+d.slots+' ranuras';if(!d.dial)t+=' · sin frecuencia del dial';if(d.err)t+=' · fallo: '+d.err;if(cat&&cat.au&&!cat.au.rx)t+=' · sin sonido del receptor'}
$('bcns').textContent=t;
if(!bcnRows.length){$('bcnt').innerHTML='<span class="mut">Nada oído todavía.</span>';return}
let h='<table><tr><th>UTC</th><th>Modo</th><th>dB</th><th>DT</th><th>Frecuencia</th><th>Mensaje</th><th>Dist.</th><th>Az</th><th></th></tr>';
bcnRows.slice().reverse().forEach(r=>{const u=new Date(r.t*1000).toISOString().substr(11,8);
h+='<tr><td>'+u+'</td><td>'+bcnEsc(r.mode)+'</td><td>'+(r.snr==null?'':Math.round(r.snr))+'</td><td>'+(r.dt==null?'':(+r.dt).toFixed(1))+'</td><td>'+(r.rf?(r.rf/1e6).toFixed(6):r.hz+' Hz')+'</td><td>'+bcnEsc(r.msg)+(r.wpm?' · '+r.wpm+' ppm':'')+'</td><td>'+(r.km!=null?r.km+' km':'')+'</td><td>'+(r.az!=null?r.az+'°':'')+'</td><td>'+(r.az!=null?'<button onclick="cmd({c:\'pos\',az:'+(+r.az)+'})">Apuntar</button>':'')+'</td></tr>'});
$('bcnt').innerHTML=h+'</table>'}
async function bcnSet(o){const r=await cmd(Object.assign({c:'bcn',since:bcnLast},o));if(r&&r[0]&&r[0].e=='bcn')bcnShow(r[0])}
async function bcnPoll(){if(!cat||cat.bc===undefined||bcnBusy)return;bcnBusy=true;try{const r=await api([{c:'bcn',since:bcnLast}]);if(r[0]&&r[0].e=='bcn')bcnShow(r[0])}catch(e){}bcnBusy=false}
setInterval(()=>{if(cat&&cat.bc!==undefined&&(bcnSt.on||bcnSt.on===undefined||cat.dc))bcnPoll()},2000);

// Sonido del equipo (caja en Raspberry / Linux): /audio.pcm da 48 kHz, 16 bits, un canal; se programa con un colchón de 0,25 s
let auCtx=null,auAbort=null,auGain=null,auOn=false,auT=0;
function auStop(){auOn=false;if(auAbort){try{auAbort.abort()}catch(e){}auAbort=null}if(auCtx){try{auCtx.close()}catch(e){}auCtx=null}auGain=null;$('caub').textContent='Escuchar'}
async function auToggle(){if(auOn){auStop();return}
const AC=window.AudioContext||window.webkitAudioContext;if(!AC||!window.ReadableStream){$('caus').textContent=' este navegador no puede reproducirlo';return}
auOn=true;auCtx=new AC();auGain=auCtx.createGain();auGain.gain.value=$('cauv').value/100;auGain.connect(auCtx.destination);auAbort=new AbortController();auT=0;$('caub').textContent='Parar';
try{const r=await fetch('/audio.pcm',{signal:auAbort.signal,cache:'no-store'});if(!r.ok||!r.body)throw new Error(r.status==503?'ya hay demasiados escuchando':'sin sonido');
const rd=r.body.getReader();let rest=null;
for(;;){const x=await rd.read();if(x.done||!auOn)break;let b=x.value;if(rest){const j=new Uint8Array(rest.length+b.length);j.set(rest);j.set(b,rest.length);b=j;rest=null}
const n=b.length>>1;if(b.length&1)rest=b.slice(n*2);if(!n||!auCtx)continue;
const now=auCtx.currentTime;if(auT>now+1.5)continue;if(auT<now+0.05)auT=now+0.25;
const buf=auCtx.createBuffer(1,n,48000),ch=buf.getChannelData(0),dv=new DataView(b.buffer,b.byteOffset,n*2);for(let i=0;i<n;i++)ch[i]=dv.getInt16(i*2,true)/32768;
const s=auCtx.createBufferSource();s.buffer=buf;s.connect(auGain);s.start(auT);auT+=n/48000}
}catch(e){if(auOn&&e&&e.message)$('caus').textContent=' '+e.message}
auStop()}

async function catPoll(){try{const r=await api([{c:'cat'}]);if(r[0].e!='cat')return;cat=r[0];$('crig').textContent=cat.rig||'';$('cf').textContent=cat.l&&cat.f?fq(cat.f):'---.---.---';
$('cm').textContent=' '+(cat.m||'')+(cat.v?' · VFO '+cat.v:'');$('cp').innerHTML=cat.ptt?' <b class="bad">TX</b>':' RX';$('cl').innerHTML=cat.l?'':' <span class="bad">sin enlace</span>';
smSet(cat.sm);smSet(cat.sm,'2');catExt(cat.x);catAct();$('pcrig').textContent=cat.rig||'';$('pcf').textContent=cat.l&&cat.f?fq(cat.f):'---.---.---';$('pcm').textContent=' '+(cat.m||'')+(cat.band?' · '+cat.band:'')+(cat.v?' · VFO '+cat.v:'');$('pcp').innerHTML=cat.ptt?' <b class="bad">TX</b>':(cat.l?' RX':' <span class="bad">sin enlace</span>');$('pcstep').textContent='paso '+($('cst').selectedOptions[0]||{}).text;$('ctx').textContent=cat.tf?'↑ '+fq(cat.tf):'';$('ctn').textContent=cat.tn?(cat.tf?' · ':'')+'CTCSS '+cat.tn.toFixed(1)+' Hz':'';
const t=cat.tr||{};$('ctr').textContent=t.on&&t.en?' · siguiendo '+(t.n||'')+' (Doppler '+(t.dop/1000).toFixed(1)+' kHz)':'';$('ctrk').textContent=t.en?'Seguir satélite: sí':'Seguir satélite: no';
$('cptt').disabled=!cat.pa;document.querySelectorAll('[data-cm]').forEach(b=>{b.style.outline=b.dataset.cm==cat.m?'2px solid var(--sel)':'';b.style.display=cat.modes&&cat.modes.length&&cat.modes.indexOf(b.dataset.cm)<0?'none':''});catX()}catch(e){}}
// Elegir la emisora de la lista del Hamlib instalado (rigctl -l) y el puerto serie de los que hay. Solo Raspberry / Linux.
let RIGS=null;
function setK(k,v){const el=document.querySelector('[data-plat="pi"] [data-k="'+k+'"]')||document.querySelector('[data-k="'+k+'"]');if(!el)return;el.value=v;el.dispatchEvent(new Event('input'))}
async function rigLoad(){if(RIGS)return;try{const r=await api([{c:'riglist'}]);const l=r.find(x=>x.e=='riglist');if(!l)return;RIGS=l.rigs||[];
if(RIGS.length){$('rigpick').style.display='';rigFill()}
const ps=l.ports||[];if(ps.length){$('portpick').style.display='';const s=$('portsel');s.textContent='';const o0=document.createElement('option');o0.value='';o0.textContent='— elegir —';s.appendChild(o0);ps.forEach(p=>{const o=document.createElement('option');o.value=p;o.textContent=p.replace('/dev/serial/by-id/','');s.appendChild(o)})}}catch(e){}}
function rigFill(){const q=$('rigq').value.toLowerCase().split(/\s+/).filter(Boolean),s=$('rigsel');s.textContent='';const o0=document.createElement('option');o0.value='';
const l=RIGS.filter(r=>{const t=(r[0]+' '+r[1]+' '+r[2]).toLowerCase();return q.every(w=>t.indexOf(w)>=0)});o0.textContent='— '+l.length+' de '+RIGS.length+' —';s.appendChild(o0);
l.slice(0,400).forEach(r=>{const o=document.createElement('option');o.value=r[0];o.textContent=r[1]+' '+r[2]+' ('+r[0]+')';o.dataset.n=r[2];s.appendChild(o)})}
function rigPick(){const o=$('rigsel').selectedOptions[0];if(!o||!o.value)return;setK('cat.model',o.value);setK('cat.name',o.dataset.n)}
function portPick(){const v=$('portsel').value;if(v)setK('cat.device',v)}
// Funciones de la emisora (catset act): telegrafía, mensajes, memorias propias, escaneo, encendido. Solo las que dice tener.
let aSig='';
function act(a,arg){const d={c:'catset',act:a};if(arg!==undefined)d.arg=arg;cmd(d)}
function actCw(){const t=$('acw').value.trim();if(t)act('cw',t)}
function actMem(){const n=+$('amem').value;if(n>=1)act('mem',n)}
function catAct(){const e=$('cact'),a=cat&&cat.act;if(!a||!a.length){e.style.display='none';return}e.style.display='';
const sig=a.join()+'|'+cat.txok;if(sig==aSig)return;aSig=sig;const A=n=>a.indexOf(n)>=0,tx=cat.txok?'':' disabled',n5=[1,2,3,4,5];let h='';
if(A('cw'))h+='<div class="row"><input id="acw" maxlength="50" placeholder="Texto en CW (letras, cifras y / ? . , = -)" style="flex:1;min-width:200px"'+tx+'><button onclick="actCw()"'+tx+'>Enviar CW</button>'+(A('cwstop')?'<button onclick="act(\'cwstop\')">Parar</button>':'')+'</div>';
if(A('kmem'))h+='<div class="row"><span class="mut">Memorias del manipulador </span>'+n5.map(i=>'<button onclick="act(\'kmem\','+i+')"'+tx+'>'+i+'</button>').join('')+'</div>';
if(A('kmsg'))h+='<div class="row"><span class="mut">Mensajes de CW </span>'+n5.map(i=>'<button onclick="act(\'kmsg\','+i+')"'+tx+'>'+i+'</button>').join('')+'</div>';
if(A('voice'))h+='<div class="row"><span class="mut">Mensajes de voz </span>'+n5.map(i=>'<button onclick="act(\'voice\','+i+')"'+tx+'>'+i+'</button>').join('')+'<button onclick="act(\'voice\',0)">Parar</button></div>';
if(A('mem'))h+='<div class="row"><span class="mut">Memoria de la emisora </span><input id="amem" type="number" min="1" max="99" style="width:80px" placeholder="1-99"><button onclick="actMem()">Ir</button>'+(A('vm')?'<button onclick="act(\'vm\')">V / M</button>':'')+(A('m2v')?'<button onclick="act(\'m2v\')">Memoria → VFO</button>':'')+(A('v2m')?'<button onclick="if(confirm(\'Se escribirá el VFO en la memoria elegida de la emisora. ¿Seguir?\'))act(\'v2m\')">VFO → memoria</button>':'')+'</div>';
if(A('scan')||A('bandup'))h+='<div class="row">'+(A('scan')?'<button onclick="act(\'scan\',true)">Escanear</button><button onclick="act(\'scan\',false)">Parar escaneo</button>':'')+(A('banddown')?'<button onclick="act(\'banddown\')">Banda −</button>':'')+(A('bandup')?'<button onclick="act(\'bandup\')">Banda +</button>':'')+'</div>';
if(A('dimmer'))h+='<div class="row"><span class="mut">Luz de la pantalla </span><input type="range" min="1" max="15" value="8" style="flex:1;max-width:260px" onchange="act(\'dimmer\',+this.value)"></div>';
if(A('power'))h+='<div class="row"><button onclick="act(\'power\',true)">Encender la emisora</button><button class="stop" onclick="if(confirm(\'¿Apagar la emisora?\'))act(\'power\',false)">Apagar</button></div>';
$('cactb').innerHTML=h;$('cactn').textContent=(A('kmem')?'En las Yaesu, «Enviar CW» graba el texto en la memoria 1 del manipulador (sustituye lo que hubiera) y lo reproduce desde ahí. ':'')+(cat.txok?'Enviar CW, las memorias del manipulador y los mensajes hacen emitir.':'Lo que hace emitir (CW, memorias del manipulador y mensajes) está apagado: se permite con cat.ptt, como el PTT.')}
// Mandos de la emisora (Hamlib): niveles, funciones, RIT / XIT, repetidor y medidores. Se pintan cuando cambia lo que hay y
// después solo se actualizan los valores (sin tocar el que se está moviendo).
const XL={RFPOWER:['Potencia','p'],AF:['Volumen (AF)','p'],RF:['Ganancia RF','p'],SQL:['Silenciador','p'],MICGAIN:['Micrófono','p'],COMP:['Compresor','p'],NR:['Reducción de ruido','p'],VOXGAIN:['VOX','p'],
AGC:['AGC','s',[[0,'Apagado'],[1,'Muy rápido'],[2,'Rápido'],[5,'Medio'],[3,'Lento'],[6,'Auto']]],PREAMP:['Preamplificador','s',[[0,'No'],[10,'10 dB'],[20,'20 dB']]],ATT:['Atenuador','s',[[0,'No'],[6,'6 dB'],[10,'10 dB'],[12,'12 dB'],[18,'18 dB'],[20,'20 dB']]],
KEYSPD:['Manipulador ppm','n'],IF:['IF shift Hz','n'],NOTCHF:['Notch Hz','n'],
NB:['Supresor de ruido (nivel)','p'],MONITOR_GAIN:['Monitor (nivel)','p'],ANTIVOX:['Anti-VOX','p'],CWPITCH:['Tono de CW Hz','n'],BKINDL:['Retardo del break-in','n'],VOXDELAY:['Retardo del VOX','n'],
SQLT:['Umbral del silenciador','n'],AAGCT:['Umbral del AGC de audio','n'],LOWCUT:['Corte de graves Hz','n'],
KEYER:['Manipulador electrónico','s',[[0,'No'],[1,'Sí']]],CONTOUR:['Contour','s',[[0,'No'],[1,'Sí']]],CONTOUR_FREQ:['Contour Hz','n'],APF_FREQ:['APF Hz','n']};
const XF={NB:'NB',NR:'NR',ANF:'Notch auto',MN:'Notch manual',COMP:'Compresor',VOX:'VOX',TUNER:'Acoplador',LOCK:'Bloqueo',FBKIN:'Break-in',MON:'Monitor',APF:'APF',SQL:'Silenciador',AAGC:'AGC de audio',AFILT:'Filtros de audio',ALIM:'Limitador',MUTE:'Silencio',DEEMP:'Deénfasis FM',STEREO:'Estéreo WFM'};
const XM={RFPOWER_METER:['Potencia',1],SWR:['ROE',0],ALC:['ALC',1],COMP_METER:['Compresión',1],ID_METER:['Corriente',1]};
let xSig='';
function catExt(x){const e=$('cx');if(!x){e.style.display='none';return}e.style.display='';const lv=Object.fromEntries(x.lv||[]),fn=Object.fromEntries(x.fn||[]),set=x.set||[];
const sig=JSON.stringify([Object.keys(lv).sort(),Object.keys(fn).sort(),set]);
if(sig!=xSig){xSig=sig;let h='';for(const n in XL){if(!(n in lv)&&set.indexOf(n)<0)continue;const d=XL[n],dis=set.indexOf(n)<0?' disabled':'';
if(d[1]=='p')h+='<label class="f">'+d[0]+' <span class="row" style="margin:0"><input type="range" min="0" max="100" data-xl="'+n+'" data-k2="p" style="flex:1"'+dis+'><span data-xv="'+n+'" style="min-width:40px;color:var(--fg)"></span></span></label>';
else if(d[1]=='s')h+='<label class="f">'+d[0]+' <select data-xl="'+n+'" data-k2="s"'+dis+'>'+d[2].map(o=>'<option value="'+o[0]+'">'+o[1]+'</option>').join('')+'</select></label>';
else h+='<label class="f">'+d[0]+' <input type="number" data-xl="'+n+'" data-k2="n"'+dis+'></label>'}
$('cxl').innerHTML=h;
$('cxf').innerHTML=Object.keys(XF).filter(n=>n in fn||set.indexOf('fn:'+n)>=0).map(n=>'<button data-xf="'+n+'"'+(set.indexOf('fn:'+n)<0?' disabled':'')+'>'+XF[n]+'</button>').join('');
let o='';if(set.indexOf('RIT')>=0)o+='<label class="f">RIT Hz <span class="row" style="margin:0"><input type="number" step="10" id="xrit" style="flex:1"><button onclick="cmd({c:\'catset\',rit:0})">0</button></span></label>';
if(set.indexOf('XIT')>=0)o+='<label class="f">XIT Hz <span class="row" style="margin:0"><input type="number" step="10" id="xxit" style="flex:1"><button onclick="cmd({c:\'catset\',xit:0})">0</button></span></label>';
if(set.indexOf('RPTR')>=0)o+='<label class="f">Repetidor <select id="xrs"><option value="">Símplex</option><option value="+">+</option><option value="-">−</option></select></label>'+('ro' in x?'<label class="f">Desplazamiento kHz <input type="number" step="5" id="xro"></label>':'');
$('cxo').innerHTML=o;
document.querySelectorAll('[data-xl]').forEach(el=>el.addEventListener('change',()=>{const n=el.dataset.xl;let v=+el.value;if(el.dataset.k2=='p')v=v/100;cmd({c:'catset',lvl:n,v:v})}));
document.querySelectorAll('[data-xl][data-k2="p"]').forEach(el=>el.addEventListener('input',()=>{const t=document.querySelector('[data-xv="'+el.dataset.xl+'"]');if(t)t.textContent=el.value+' %'}));
document.querySelectorAll('[data-xf]').forEach(b=>b.addEventListener('click',()=>cmd({c:'catset',fn:b.dataset.xf,on:!b.classList.contains('on')})));
if($('xrit'))$('xrit').addEventListener('change',()=>cmd({c:'catset',rit:Math.round(+$('xrit').value)}));
if($('xxit'))$('xxit').addEventListener('change',()=>cmd({c:'catset',xit:Math.round(+$('xxit').value)}));
const rp=()=>{const o2={c:'catset',rs:$('xrs').value};if($('xro'))o2.ro=Math.round(+$('xro').value*1000);cmd(o2)};if($('xrs'))$('xrs').addEventListener('change',rp);if($('xro'))$('xro').addEventListener('change',rp)}
document.querySelectorAll('[data-xl]').forEach(el=>{if(el===document.activeElement)return;const v=lv[el.dataset.xl];if(v==null)return;if(el.dataset.k2=='p'){el.value=Math.round(v*100);const t=document.querySelector('[data-xv="'+el.dataset.xl+'"]');if(t)t.textContent=Math.round(v*100)+' %'}else el.value=Math.round(v)});
document.querySelectorAll('[data-xf]').forEach(b=>{const on=!!fn[b.dataset.xf];b.classList.toggle('on',on);b.style.outline=on?'2px solid var(--sel)':''});
const ae=document.activeElement;if($('xrit')&&ae!==$('xrit'))$('xrit').value=x.rit||0;if($('xxit')&&ae!==$('xxit'))$('xxit').value=x.xit||0;if($('xrs')&&ae!==$('xrs')&&ae!==$('xro')){$('xrs').value=x.rs||'';if($('xro'))$('xro').value=(x.ro||0)/1000}
const ms=Object.keys(XM).filter(n=>n in lv);$('cxm').innerHTML=ms.length?'<div class="row mut">Medidores'+(cat&&cat.ptt?'':' (al emitir)')+'</div>'+ms.map(n=>{const v=lv[n],d=XM[n],pc=d[1]?Math.min(100,v*100):Math.min(100,(v-1)*50);return '<div class="row" style="margin:3px 0"><span style="width:70px" class="mut">'+d[0]+'</span><div style="flex:1;height:10px;background:var(--btn);border-radius:5px;overflow:hidden"><div style="height:100%;width:'+Math.max(0,pc)+'%;background:'+(n=='SWR'&&v>2?'var(--red)':'var(--acc)')+'"></div></div><span style="width:60px;text-align:right">'+(d[1]?Math.round(v*100)+' %':v.toFixed(1))+'</span></div>'}).join(''):''}
function catF(){const v=parseFloat($('cfi').value);if(v>0)cmd({c:'catset',f:Math.round(v*1e6)})}
function catT(n){if(!cat||!cat.f)return;const s=+$('cst').value;cmd({c:'catset',f:(Math.floor(cat.f/s)+n)*s+(n<0&&cat.f%s?s:0)})}
function catTrk(){cmd({c:'cattrack',on:!(cat&&cat.tr&&cat.tr.en)})}
function catX(){if(!cat)return;$('csplit').style.outline=cat.sp?'2px solid var(--sel)':'';
if(mems&&mems.bands&&!$('cbands').childElementCount)$('cbands').innerHTML=mems.bands.map(b=>`<button data-cb="${b}" onclick="cmd({c:'catset',band:'${b}'})">${b}</button>`).join('');
document.querySelectorAll('[data-cb]').forEach(b=>b.style.outline=b.dataset.cb==cat.band?'2px solid var(--sel)':'');
if(cat.ants&&cat.ants.length){$('cantr').style.display='';const k=cat.ants.join('|');if($('cants').dataset.k!==k){$('cants').dataset.k=k;$('cants').textContent='';cat.ants.forEach(a=>{const b=document.createElement('button');b.textContent=a;b.dataset.ca=a;b.onclick=()=>cmd({c:'catset',ant:a});$('cants').appendChild(b)})}document.querySelectorAll('[data-ca]').forEach(b=>b.style.outline=b.dataset.ca==cat.ant?'2px solid var(--sel)':'')}else $('cantr').style.display='none';
if(cat.lnaR){$('clnar').style.display='';$('clna').textContent=' '+cat.lna+' ';$('clnat').textContent=' de '+cat.lnaR[0]+' a '+cat.lnaR[1]}else $('clnar').style.display='none';
$('decc').style.display=cat.dc!==undefined?'':'none';$('bcnc').style.display=cat.bc!==undefined?'':'none';if(cat.au){$('caur').style.display='';$('caus').textContent=cat.au.fail?' SDRconnect no manda el sonido':auOn?(cat.au.rx?' sonando · nivel '+(cat.au.pk||0)+' %':(cat.run===false?' el receptor está parado':' esperando el sonido…')):''}else{$('caur').style.display='none';if(auOn)auStop()}
if(cat.run!==undefined){$('cprofr').style.display='';$('crun').textContent=(cat.run?' receptor en marcha':' receptor parado'+(cat.busy?': puede tenerlo '+cat.busy:''))+(cat.snr!==undefined?' · S/N '+cat.snr+' dB':'')}else $('cprofr').style.display='none';
if(cat.bw){$('cbwr').style.display='';if(!$('cbw').childElementCount)$('cbw').innerHTML=BWS.map(v=>`<option value="${v}">${(v/1000).toLocaleString('es')} kHz</option>`).join('');if(![...$('cbw').options].some(o=>+o.value==cat.bw)){const o=document.createElement('option');o.value=cat.bw;o.textContent=(cat.bw/1000).toLocaleString('es')+' kHz';$('cbw').appendChild(o)}$('cbw').value=cat.bw}
if(!window.ibpOn)$('ibpst').textContent=cat.ibp?'En el aire: '+cat.ibp:'Sintoniza 14.100 / 18.110 / 21.150 / 24.930 / 28.200'}
async function memLoad(){if(!INFO||!INFO.caps||!INFO.caps.cat)return;try{const r=await api([{c:'mem'}]);if(r[0].e=='mem'){mems=r[0];memShow()}}catch(e){}}
async function memOp(o){try{const r=await api([Object.assign({c:'mem'},o)]);const e=r.find(x=>x.e=='err');if(e){toast('mem: '+e.m);return}mems=r[0];memShow()}catch(e){}}
function memShow(){const l=(mems&&mems.l)||[];$('cmem').innerHTML=l.length?l.map((m,i)=>`<div class="row"><button style="flex:1;text-align:left" onclick="memOp({op:'go',i:${i}})"><b>${sEsc(m.n||'')}</b> <span class="mut">${fq(m.f)} ${m.m||''}${m.tf?' ↑'+fq(m.tf):''}${m.t?' · '+m.t+' Hz':''}</span></button><button onclick="if(confirm('¿Borrar?'))memOp({op:'del',i:${i}})">×</button></div>`).join(''):'Sin memorias';catX()}
function swRun(on){if(!on){cmd({c:'sweep',on:false});return}cmd({c:'sweep',on:true,from:+$('swf').value,to:+$('swt').value,step:+$('sws').value})}
function swGo(){if(swd&&swd.best!=null)cmd({c:'pos',az:swd.best})}
async function swPoll(){try{const r=await api([{c:'sweep'}]);const d=r[0];if(d.e!='sweep')return;swd=d;swDraw(d);
$('swst').textContent=d.run?'Barrido '+(d.i+1)+' / '+d.n+(d.az!=null?' · '+d.az+'°':''):(d.best!=null?'Máximo '+d.best.toLocaleString('es')+'° ('+(d.db>=0?'+':'')+d.db.toLocaleString('es')+' dB S9)':(d.n?'Sin lecturas del S-meter':'Barrido: el S-meter en cada punto del giro'));
$('swgo').disabled=d.run||d.best==null;$('swcsv').style.display=!d.run&&d.best!=null?'':'none'}catch(e){}}
function swDraw(d){const c=$('swc'),x=c.getContext('2d'),W=c.width,R=W/2-18,C=W/2;x.clearRect(0,0,W,W);x.strokeStyle='#2a3a4a';x.lineWidth=1;
for(let k=1;k<=3;k++){x.beginPath();x.arc(C,C,R*k/3,0,7);x.stroke()}for(let a=0;a<360;a+=30){const r=a*Math.PI/180;x.beginPath();x.moveTo(C,C);x.lineTo(C+Math.sin(r)*R,C-Math.cos(r)*R);x.stroke()}
x.fillStyle='#e74c3c';x.font='12px sans-serif';x.textAlign='center';x.fillText('N',C,12);const p=(d.pts||[]).filter(q=>q[1]!=null);if(!p.length)return;
let lo=Math.min(...p.map(q=>q[1])),hi=Math.max(...p.map(q=>q[1]));if(hi-lo<3)lo=hi-3;x.strokeStyle='#28b5e1';x.lineWidth=2.5;x.beginPath();let f=1;
for(const q of d.pts){if(q[1]==null){f=1;continue}const r=R*(.1+.9*(q[1]-lo)/(hi-lo)),a=q[0]*Math.PI/180,X=C+Math.sin(a)*r,Y=C-Math.cos(a)*r;if(f){x.moveTo(X,Y);f=0}else x.lineTo(X,Y)}x.stroke();
if(d.best!=null){const a=d.best*Math.PI/180;x.strokeStyle='#3ce68a';x.beginPath();x.moveTo(C,C);x.lineTo(C+Math.sin(a)*R,C-Math.cos(a)*R);x.stroke()}}
// ---- Cabecera: aspecto
(function(){const b=$('themeBtn'),m=$('themeMenu'),L={sistema:'automático',claro:'claro',oscuro:'oscuro',rojo:'nocturno (rojo)',verde:'táctico (verde)',azul:'táctico (azul)'};
const S0='<svg xmlns="http://www.w3.org/2000/svg" width="16" height="16" fill="currentColor" viewBox="0 0 16 16" aria-hidden="true">',LU='<path d="M6 .278a.77.77 0 0 1 .08.858 7.2 7.2 0 0 0-.878 3.46c0 4.021 3.278 7.277 7.318 7.277q.792-.001 1.533-.16a.79.79 0 0 1 .81.316.73.73 0 0 1-.031.893A8.35 8.35 0 0 1 8.344 16C3.734 16 0 12.286 0 7.71 0 4.266 2.114 1.312 5.124.06A.75.75 0 0 1 6 .278"/>';
const ICS={sistema:S0+'<path d="M8 15A7 7 0 1 0 8 1zm0 1A8 8 0 1 1 8 0a8 8 0 0 1 0 16"/></svg>',claro:S0+'<path d="M8 11a3 3 0 1 1 0-6 3 3 0 0 1 0 6m0 1a4 4 0 1 0 0-8 4 4 0 0 0 0 8M8 0a.5.5 0 0 1 .5.5v2a.5.5 0 0 1-1 0v-2A.5.5 0 0 1 8 0m0 13a.5.5 0 0 1 .5.5v2a.5.5 0 0 1-1 0v-2A.5.5 0 0 1 8 13m8-5a.5.5 0 0 1-.5.5h-2a.5.5 0 0 1 0-1h2a.5.5 0 0 1 .5.5M3 8a.5.5 0 0 1-.5.5h-2a.5.5 0 0 1 0-1h2A.5.5 0 0 1 3 8m10.657-5.657a.5.5 0 0 1 0 .707l-1.414 1.415a.5.5 0 1 1-.707-.708l1.414-1.414a.5.5 0 0 1 .707 0m-9.193 9.193a.5.5 0 0 1 0 .707L3.05 13.657a.5.5 0 0 1-.707-.707l1.414-1.414a.5.5 0 0 1 .707 0m9.193 2.121a.5.5 0 0 1-.707 0l-1.414-1.414a.5.5 0 0 1 .707-.707l1.414 1.414a.5.5 0 0 1 0 .707M4.464 4.465a.5.5 0 0 1-.707 0L2.343 3.05a.5.5 0 1 1 .707-.707l1.414 1.414a.5.5 0 0 1 0 .708"/></svg>',oscuro:S0+LU+'</svg>',rojo:S0+LU+'<path d="M10.794 3.148a.217.217 0 0 1 .412 0l.387 1.162c.173.518.579.924 1.097 1.097l1.162.387a.217.217 0 0 1 0 .412l-1.162.387a1.73 1.73 0 0 0-1.097 1.097l-.387 1.162a.217.217 0 0 1-.412 0l-.387-1.162A1.73 1.73 0 0 0 9.31 6.593l-1.162-.387a.217.217 0 0 1 0-.412l1.162-.387a1.73 1.73 0 0 0 1.097-1.097z"/></svg>',verde:S0+LU+'</svg>',azul:S0+LU+'</svg>'};
const p=()=>{const k=TEMA.modo();b.innerHTML=ICS[k]||ICS.sistema;b.title='Aspecto: '+L[k];m.querySelectorAll('button').forEach(x=>x.classList.toggle('on',x.dataset.t===k))};
b.addEventListener('click',e=>{e.stopPropagation();m.classList.toggle('open')});m.addEventListener('click',e=>{const x=e.target.closest('button[data-t]');if(!x)return;TEMA.poner(x.dataset.t);p();m.classList.remove('open')});
document.addEventListener('click',()=>m.classList.remove('open'));p();
const sc=$('selCoord'),su=$('selUnits');sc.value=coordPref();su.value=unitPref();
sc.addEventListener('change',()=>{try{localStorage.setItem('rotor-coord',sc.value)}catch(e){}info()});su.addEventListener('change',()=>{try{localStorage.setItem('rotor-units',su.value)}catch(e){}info();poll()})})();
(function(){const l=document.createElement('link');l.rel='icon';l.href=document.querySelector('header .logo').src;document.head.appendChild(l)})();
window.addEventListener('hashchange',()=>show(location.hash.slice(1)));show((location.hash||'#main').slice(1));info().then(loadConfig);poll();setInterval(poll,1000);setInterval(info,5000);setInterval(raw,2000);
</script></body></html>
)HTML";

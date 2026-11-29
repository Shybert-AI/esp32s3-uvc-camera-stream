#pragma once
// A modern, responsive UVC camera monitor page, served from ESP32 flash.
// Kept as a C string so no filesystem (SPIFFS/LittleFS) is required.

static const char INDEX_HTML[] = R"HTML(<!doctype html>
<html lang="zh-CN">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1, viewport-fit=cover">
<meta name="theme-color" content="#0b1020">
<title>UVC 实时监控 · ESP32-S3</title>
<style>
:root{
  --bg0:#070b16; --bg1:#0d1428; --panel:rgba(20,27,48,.72);
  --line:rgba(255,255,255,.09); --txt:#e9eeff; --mut:#8b96bb;
  --a1:#5b8cff; --a2:#22d3ee; --live:#ff4d6d; --ok:#34d399;
  --shadow:0 20px 60px rgba(0,0,0,.5);
}
*{box-sizing:border-box}
html,body{margin:0;min-height:100%}
body{
  font-family:-apple-system,BlinkMacSystemFont,"Segoe UI","PingFang SC","Microsoft YaHei",sans-serif;
  color:var(--txt); min-height:100vh; padding:22px clamp(14px,3vw,38px) 46px;
  background:
    radial-gradient(1100px 560px at 8% -12%,rgba(91,140,255,.22),transparent 60%),
    radial-gradient(900px 520px at 105% -5%,rgba(34,211,238,.16),transparent 55%),
    linear-gradient(160deg,var(--bg0),var(--bg1) 58%,#080e1c);
}
.app{max-width:1400px;margin:0 auto}
.topbar{display:flex;align-items:center;justify-content:space-between;gap:16px;margin-bottom:22px;flex-wrap:wrap}
.brand{display:flex;align-items:center;gap:14px}
.glyph{width:46px;height:46px;border-radius:14px;background:linear-gradient(135deg,var(--a1),var(--a2));
  display:grid;place-items:center;box-shadow:0 10px 26px rgba(91,140,255,.42)}
.glyph svg{width:25px;height:25px;fill:#fff}
.brand h1{font-size:19px;margin:0;font-weight:650;letter-spacing:.3px}
.brand p{margin:3px 0 0;font-size:12px;color:var(--mut)}
.badges{display:flex;gap:10px;flex-wrap:wrap}
.badge{display:flex;align-items:center;gap:8px;padding:8px 14px;border:1px solid var(--line);
  border-radius:999px;background:var(--panel);font-size:12px;backdrop-filter:blur(10px)}
.dot{width:8px;height:8px;border-radius:50%;background:var(--mut)}
.dot.on{background:var(--ok);box-shadow:0 0 0 4px rgba(52,211,153,.16)}
.dot.live{background:var(--live);box-shadow:0 0 0 4px rgba(255,77,109,.16);animation:pulse 1.5s infinite}
@keyframes pulse{50%{opacity:.35}}
.layout{display:grid;grid-template-columns:minmax(0,1fr) 300px;gap:20px;align-items:start}
@media(max-width:980px){.layout{grid-template-columns:1fr}}
.card{background:var(--panel);border:1px solid var(--line);border-radius:18px;
  box-shadow:var(--shadow);backdrop-filter:blur(16px)}
.viewer{padding:10px}
.screen{position:relative;border-radius:12px;overflow:hidden;background:#04070f;aspect-ratio:16/9;display:grid;place-items:center}
.screen img{width:100%;height:100%;object-fit:contain;display:block;
  filter:contrast(1.14) saturate(1.12) brightness(1.02)}
.screen img.vivid{filter:none}
.holder{position:absolute;inset:0;display:flex;flex-direction:column;align-items:center;justify-content:center;
  gap:14px;color:var(--mut);text-align:center;padding:24px;transition:.3s}
.holder svg{width:56px;height:56px;opacity:.45}
.holder b{color:var(--txt);font-size:15px;font-weight:600}
.holder span{font-size:12px;line-height:1.7;max-width:340px}
.tag{position:absolute;top:14px;padding:6px 11px;border-radius:8px;background:rgba(4,7,15,.66);
  backdrop-filter:blur(6px);font-size:11px;font-variant-numeric:tabular-nums;letter-spacing:.3px}
.tag.l{left:14px;display:flex;align-items:center;gap:7px;font-weight:600}
.tag.r{right:14px}
.toolbar{display:flex;gap:10px;padding:14px 8px 6px;flex-wrap:wrap}
button{font:inherit;cursor:pointer;border:1px solid var(--line);border-radius:11px;padding:11px 16px;
  font-size:13px;font-weight:600;color:var(--txt);background:rgba(255,255,255,.055);
  display:inline-flex;align-items:center;gap:8px;transition:.18s}
button:hover{background:rgba(255,255,255,.12);transform:translateY(-1px)}
button:active{transform:translateY(0)}
button.primary{background:linear-gradient(135deg,var(--a1),#7c6bff);border-color:transparent;
  box-shadow:0 9px 22px rgba(91,140,255,.36)}
button.primary:hover{box-shadow:0 12px 28px rgba(91,140,255,.52)}
button svg{width:16px;height:16px;fill:currentColor}
.side{display:flex;flex-direction:column;gap:16px}
.panel{padding:18px}
.panel h2{font-size:11px;text-transform:uppercase;letter-spacing:1.3px;color:var(--mut);margin:0 0 14px;font-weight:700}
.stat{display:flex;align-items:center;justify-content:space-between;padding:10px 0;border-bottom:1px solid var(--line)}
.stat:last-child{border-bottom:0}
.stat .k{font-size:12px;color:var(--mut);display:flex;align-items:center;gap:9px}
.stat .k svg{width:15px;height:15px;fill:var(--mut)}
.stat .v{font-size:13px;font-weight:600;font-variant-numeric:tabular-nums;text-align:right;max-width:62%;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
.tips{font-size:11px;line-height:1.85;color:var(--mut)}
.tips code{background:rgba(255,255,255,.07);padding:1px 6px;border-radius:5px;color:#cbd5ff}
.foot{margin-top:18px;text-align:center;font-size:11px;color:var(--mut);opacity:.75}
</style>
</head>
<body>
<div class="app">
  <header class="topbar">
    <div class="brand">
      <div class="glyph"><svg viewBox="0 0 24 24"><path d="M9 4h6a2 2 0 0 1 2 2v1h2a2 2 0 0 1 2 2v9a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2V9a2 2 0 0 1 2-2h2V6a2 2 0 0 1 2-2zm0 3h6V6H9v1zm3 4a3.5 3.5 0 1 0 0 7 3.5 3.5 0 0 0 0-7z"/></svg></div>
      <div><h1>UVC 实时监控</h1><p>ESP32-S3 · USB Camera · MJPEG Stream</p></div>
    </div>
    <div class="badges">
      <div class="badge"><span class="dot on" id="camDot"></span><span id="camText">摄像头检测中</span></div>
      <div class="badge"><span class="dot" id="liveDot"></span><span id="ipText">--</span></div>
    </div>
  </header>

  <div class="layout">
    <section class="card viewer">
      <div class="screen" id="screen">
        <div class="holder" id="holder">
          <svg viewBox="0 0 24 24"><path d="M17 10.5V7a1 1 0 0 0-1-1H4a1 1 0 0 0-1 1v10a1 1 0 0 0 1 1h12a1 1 0 0 0 1-1v-3.5l4 4v-11l-4 4z"/></svg>
          <b>等待视频流</b>
          <span>点击下方「开始实时流」查看画面，或先「拍一张快照」。</span>
        </div>
        <img id="view" src="" alt="camera" style="display:none">
        <div class="tag l" id="liveTag" style="display:none"><span class="dot live"></span>LIVE</div>
        <div class="tag r" id="resTag" style="display:none">--</div>
      </div>
      <div class="toolbar">
        <button class="primary" id="btnStream"><svg viewBox="0 0 24 24"><path d="M8 5v14l11-7z"/></svg><span>开始实时流</span></button>
        <button id="btnStill"><svg viewBox="0 0 24 24"><path d="M9 4h6l1 2h4a2 2 0 0 1 2 2v10a2 2 0 0 1-2 2H4a2 2 0 0 1-2-2V8a2 2 0 0 1 2-2h4l1-2zm3 4a5 5 0 1 0 0 10 5 5 0 0 0 0-10z"/></svg>拍一张快照</button>
        <button id="btnSave"><svg viewBox="0 0 24 24"><path d="M12 3v12m0 0l-4-4m4 4l4-4M5 19h14"/></svg>下载画面</button>
        <button id="btnEnhance"><svg viewBox="0 0 24 24"><path d="M12 3l1.9 5.6L19.5 10l-5.6 1.9L12 17.5l-1.9-5.6L4.5 10l5.6-1.4L12 3zm7 11l.9 2.6 2.6.9-2.6.9L19 21l-.9-2.6-2.6-.9 2.6-.9L19 14z"/></svg><span>画质增强：开</span></button>
        <button id="btnFull"><svg viewBox="0 0 24 24"><path d="M4 4h6v2H6v4H4V4zm10 0h6v6h-2V6h-4V4zM4 14h2v4h4v2H4v-6zm14 0h2v6h-6v-2h4v-4z"/></svg>全屏</button>
      </div>
    </section>

    <aside class="side">
      <section class="card panel">
        <h2>设备状态</h2>
        <div class="stat"><span class="k"><svg viewBox="0 0 24 24"><path d="M4 6h16v12H4z"/></svg>分辨率</span><span class="v" id="sRes">--</span></div>
        <div class="stat"><span class="k"><svg viewBox="0 0 24 24"><path d="M12 4a8 8 0 1 0 8 8h-8V4z"/></svg>实时帧率</span><span class="v" id="sFps">-- fps</span></div>
        <div class="stat"><span class="k"><svg viewBox="0 0 24 24"><path d="M4 4h16v16H4z"/></svg>累计帧数</span><span class="v" id="sFrames">0</span></div>
        <div class="stat"><span class="k"><svg viewBox="0 0 24 24"><path d="M12 2a7 7 0 0 0-7 7c0 5 7 13 7 13s7-8 7-13a7 7 0 0 0-7-7z"/></svg>网络模式</span><span class="v" id="sMode">--</span></div>
        <div class="stat"><span class="k"><svg viewBox="0 0 24 24"><path d="M4 7h16v10H4z"/></svg>设备地址</span><span class="v" id="sIp">--</span></div>
        <div class="stat"><span class="k"><svg viewBox="0 0 24 24"><path d="M12 2a10 10 0 1 0 0 20 10 10 0 0 0 0-20zm1 10h5a5 5 0 0 0-5-5v5z"/></svg>运行时间</span><span class="v" id="sUp">--</span></div>
      </section>

      <section class="card panel">
        <h2>使用提示</h2>
        <div class="tips">
          · 视频流为 <code>MJPEG</code> 格式，浏览器原生播放。<br>
          · 快照保存当前一帧，可直接下载。<br>
          · 若连接 AP 热点，请连 <code>ESP32S3-UVC</code> 后访问 <code>192.168.4.1</code>。<br>
          · 若已连家里 WiFi，页面地址见上方「设备地址」。
        </div>
      </section>
    </aside>
  </div>
  <div class="foot">ESP32-S3 UVC Web Monitor · usb_stream driver</div>
</div>

<script>
(function(){
  const $ = id => document.getElementById(id);
  const view=$('view'), holder=$('holder'), liveTag=$('liveTag'), resTag=$('resTag');
  const btnStream=$('btnStream'), btnStill=$('btnStill'), btnSave=$('btnSave'), btnFull=$('btnFull');
  const btnEnhance=$('btnEnhance');
  const base=location.origin;
  let streaming=false, stillMode=false, enhanced=true;

  function showView(){ holder.style.display='none'; view.style.display='block'; }
  function setTags(){
    liveTag.style.display = streaming ? 'flex' : 'none';
    resTag.style.display = 'block';
  }
  function stopStream(){
    streaming=false; view.src='';
    btnStream.querySelector('span').textContent='开始实时流';
    btnStream.querySelector('svg').innerHTML='<path d="M8 5v14l11-7z"/>';
    liveTag.style.display='none';
  }
  function startStream(){
    stillMode=false; streaming=true;
    view.src = base + '/stream?t=' + Date.now();
    btnStream.querySelector('span').textContent='停止实时流';
    btnStream.querySelector('svg').innerHTML='<path d="M6 5h4v14H6zm8 0h4v14h-4z"/>';
    showView(); setTags();
  }
  btnStream.onclick = () => streaming ? stopStream() : startStream();
  btnStill.onclick = () => {
    if(streaming) stopStream();
    stillMode=true; showView(); resTag.style.display='block';
    view.src = base + '/capture?t=' + Date.now();
  };
  btnSave.onclick = () => {
    if(!view.src){ alert('请先开始实时流或拍一张快照'); return; }
    try{
      const c=document.createElement('canvas');
      c.width=view.naturalWidth||view.width; c.height=view.naturalHeight||view.height;
      c.getContext('2d').drawImage(view,0,0);
      const a=document.createElement('a');
      a.download='capture_'+Date.now()+'.jpg'; a.href=c.toDataURL('image/jpeg'); a.click();
    }catch(e){ alert('保存失败：'+e.message); }
  };
  btnEnhance.onclick = () => {
    enhanced=!enhanced;
    view.classList.toggle('vivid', !enhanced);
    btnEnhance.querySelector('span').textContent='画质增强：'+(enhanced?'开':'关');
  };
  btnFull.onclick = () => {
    const el=$('screen');
    if(document.fullscreenElement) document.exitFullscreen();
    else if(el.requestFullscreen) el.requestFullscreen();
  };
  view.addEventListener('load',()=>{ showView(); if(stillMode) resTag.style.display='block'; });
  view.addEventListener('error',()=>{ if(!streaming) holder.style.display='flex'; });

  async function refresh(){
    try{
      const r=await fetch(base+'/status?t='+Date.now(),{cache:'no-store'});
      const s=await r.json();
      $('sRes').textContent = s.w ? s.w+' × '+s.h : '--';
      $('sFps').textContent = (s.fps||0)+' fps';
      $('sFrames').textContent = s.frames||0;
      $('sMode').textContent = s.mode||'--';
      $('sIp').textContent = s.ip||'--';
      const up=s.uptime||0;
      $('sUp').textContent = Math.floor(up/60)+'分'+String(up%60).padStart(2,'0')+'秒';
      $('ipText').textContent = (s.mode||'--')+' · '+(s.ip||'--');
      const on=!!s.connected;
      $('camDot').className = 'dot '+(on?'on':'');
      $('camText').textContent = on?'摄像头已连接':'等待摄像头';
      if(s.w&&s.h) resTag.textContent = s.w+'×'+s.h;
    }catch(e){}
  }
  refresh(); setInterval(refresh,1500);
})();
</script>
</body>
</html>)HTML";

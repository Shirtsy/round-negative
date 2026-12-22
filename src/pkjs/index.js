function hexToInt(hex) {
  return parseInt(hex.replace('#', ''), 16);
}

Pebble.addEventListener('showConfiguration', function() {
  var bg = (localStorage.getItem('bg') || '#000000').toUpperCase();
  var fg = (localStorage.getItem('fg') || '#FFFFFF').toUpperCase();
  var animEnabled = localStorage.getItem('animEnabled') !== 'false';
  var animDuration = parseInt(localStorage.getItem('animDuration') || '500', 10);

  var html =
    '<!DOCTYPE html><html><head>' +
    '<meta name="viewport" content="width=device-width,initial-scale=1">' +
    '<style>' +
      '*{box-sizing:border-box}' +
      'body{font-family:sans-serif;background:#1a1a1a;color:#eee;padding:20px;margin:0}' +
      'h2{margin:0 0 16px;font-size:18px}' +
      '.tabs{display:flex;gap:10px;margin-bottom:16px}' +
      '.tab{flex:1;padding:10px;border-radius:6px;background:#2a2a2a;border:2px solid transparent;cursor:pointer;display:flex;align-items:center;gap:8px;font-size:13px}' +
      '.tab.active{border-color:#ff4700}' +
      '.dot{width:20px;height:20px;border-radius:4px;border:1px solid #666;flex-shrink:0}' +
      '.preview-wrap{display:flex;justify-content:center;margin-bottom:16px}' +
      '.preview{width:70px;height:70px;border-radius:50%;display:grid;grid-template-columns:repeat(5,8px);grid-template-rows:repeat(5,8px);place-content:center;border:2px solid #444}' +
      '.grid{display:grid;grid-template-columns:repeat(8,1fr);gap:6px;margin-bottom:20px}' +
      '.swatch{aspect-ratio:1;border-radius:4px;border:2px solid transparent;cursor:pointer}' +
      '.swatch.sel{border-color:#ff4700;transform:scale(1.1)}' +
      '.panel{background:#242424;border-radius:6px;padding:12px 14px;margin-bottom:20px}' +
      '.row{display:flex;justify-content:space-between;align-items:center;padding:6px 0;font-size:14px}' +
      '.row.disabled{opacity:0.4;pointer-events:none}' +
      'input[type=checkbox]{width:20px;height:20px;accent-color:#ff4700;cursor:pointer}' +
      'input[type=range]{width:100%;margin-top:8px;accent-color:#ff4700}' +
      'button{width:100%;padding:14px;font-size:16px;font-weight:bold;background:#ff4700;color:#fff;border:none;border-radius:6px;cursor:pointer}' +
    '</style></head><body>' +
    '<h2>Negative Watchface</h2>' +
    '<div class="tabs">' +
      '<div id="t-bg" class="tab active"><span id="d-bg" class="dot"></span>Background</div>' +
      '<div id="t-fg" class="tab"><span id="d-fg" class="dot"></span>Foreground</div>' +
    '</div>' +
    '<div class="preview-wrap"><div id="prev" class="preview"></div></div>' +
    '<div id="grid" class="grid"></div>' +
    '<div class="panel">' +
      '<div class="row">' +
        '<label for="anim-en">Animate Transitions</label>' +
        '<input id="anim-en" type="checkbox"' + (animEnabled ? ' checked' : '') + '>' +
      '</div>' +
      '<div id="dur-wrap" class="row" style="flex-direction:column;align-items:stretch">' +
        '<div style="display:flex;justify-content:space-between">' +
          '<label for="anim-dur">Animation Duration</label>' +
          '<span id="dur-val">' + animDuration + ' ms</span>' +
        '</div>' +
        '<input id="anim-dur" type="range" min="150" max="1000" step="50" value="' + animDuration + '">' +
      '</div>' +
    '</div>' +
    '<button id="save">Save Settings</button>' +
    '<script>' +
      'var state={bg:"' + bg + '",fg:"' + fg + '",active:"bg"};' +
      'var steps=["00","55","AA","FF"];' +
      'var colors=[];' +
      'for(var r=0;r<4;r++)for(var g=0;g<4;g++)for(var b=0;b<4;b++)colors.push("#"+steps[r]+steps[g]+steps[b]);' +
      'var mask=[1,1,1,1,1, 1,1,0,1,1, 1,1,1,1,1, 1,1,0,1,1, 1,1,1,1,1];' +
      'var prev=document.getElementById("prev");' +
      'var cells=mask.map(function(){var d=document.createElement("div");prev.appendChild(d);return d;});' +
      'var grid=document.getElementById("grid");' +
      'var swatches=colors.map(function(c){' +
        'var s=document.createElement("div");' +
        's.className="swatch";s.style.background=c;' +
        's.onclick=function(){state[state.active]=c;render();};' +
        'grid.appendChild(s);return {el:s,c:c};' +
      '});' +
      'var animEn=document.getElementById("anim-en");' +
      'var animDur=document.getElementById("anim-dur");' +
      'var durVal=document.getElementById("dur-val");' +
      'var durWrap=document.getElementById("dur-wrap");' +
      'function renderAnim(){' +
        'durVal.textContent=animDur.value+" ms";' +
        'durWrap.className="row"+(animEn.checked?"":" disabled");' +
      '}' +
      'animEn.onchange=renderAnim;' +
      'animDur.oninput=renderAnim;' +
      'function render(){' +
        'document.getElementById("t-bg").className="tab"+(state.active==="bg"?" active":"");' +
        'document.getElementById("t-fg").className="tab"+(state.active==="fg"?" active":"");' +
        'document.getElementById("d-bg").style.background=state.bg;' +
        'document.getElementById("d-fg").style.background=state.fg;' +
        'prev.style.background=state.bg;' +
        'for(var i=0;i<25;i++)cells[i].style.background=mask[i]?state.bg:state.fg;' +
        'var cur=state[state.active];' +
        'swatches.forEach(function(s){s.el.className="swatch"+(s.c===cur?" sel":"");});' +
      '}' +
      'document.getElementById("t-bg").onclick=function(){state.active="bg";render();};' +
      'document.getElementById("t-fg").onclick=function(){state.active="fg";render();};' +
      'document.getElementById("save").onclick=function(){' +
        'var payload={bg:state.bg,fg:state.fg,animEnabled:animEn.checked,animDuration:parseInt(animDur.value,10)};' +
        'document.location="pebblejs://close#"+encodeURIComponent(JSON.stringify(payload));' +
      '};' +
      'render();renderAnim();' +
    '</script></body></html>';

  Pebble.openURL('data:text/html,' + encodeURIComponent(html));
});

Pebble.addEventListener('webviewclosed', function(e) {
  if (!e || !e.response) return;

  try {
    var data = JSON.parse(decodeURIComponent(e.response));
    localStorage.setItem('bg', data.bg);
    localStorage.setItem('fg', data.fg);
    localStorage.setItem('animEnabled', data.animEnabled ? 'true' : 'false');
    localStorage.setItem('animDuration', String(data.animDuration));

    Pebble.sendAppMessage({
      BackgroundColor: hexToInt(data.bg),
      ForegroundColor: hexToInt(data.fg),
      AnimEnabled: data.animEnabled ? 1 : 0,
      AnimDuration: data.animDuration
    });
  } catch (err) {
    console.log('Config parse error: ' + err);
  }
});
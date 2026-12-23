'use strict';
const canvas = document.querySelector('canvas'), ctx = canvas.getContext('2d');
const device = document.querySelector('#device');
const {width: W, height: H} = canvas;

// Map each texture triangle onto the animated mesh with a 2D affine transform.
function drawMesh(image, p, uv) {
  for (let i=0;i<p.length;i+=6) {
    const [x,y,X,Y,r,s]=p.subarray(i,i+6);
    const [u,v,U,V,a,b]=uv.subarray(i,i+6);
    const det=(U-u)*(b-v)-(V-v)*(a-u);
    if (Math.abs(det)<1e-9) continue;
    ctx.save();
    ctx.beginPath(); ctx.moveTo(x,y); ctx.lineTo(X,Y); ctx.lineTo(r,s);
    ctx.closePath(); ctx.clip();
    ctx.transform(((X-x)*(b-v)-(r-x)*(V-v))/det, ((Y-y)*(b-v)-(s-y)*(V-v))/det,
                  ((r-x)*(U-u)-(X-x)*(a-u))/det, ((s-y)*(U-u)-(Y-y)*(a-u))/det,x,y);
    ctx.drawImage(image,-u,-v,1,1);
    ctx.restore();
  }
}

async function start() {
  const image=new Image();
  image.src='dino_red.png';
  const [wb,text]=await Promise.all([WithBones(),fetch('dino.json').then(r=>r.text()),image.decode()]);
  if (!wb.ccall('load_dino','number',['string'],[text])) throw Error('Cannot load dino.json');
  device.textContent='Canvas 2D';
  const slider=document.querySelector('input'), time=document.querySelector('output');
  const play=document.querySelector('#play'), clips=document.querySelectorAll('[data-id]');
  let t=0, clip=1, playing=true, last=performance.now();
  let duration;
  function selectClip() {
    duration=wb._select_clip(clip);
    if (!(duration>0)) throw Error('Missing animation or invalid duration');
    slider.max=duration;
  }
  selectClip();
  function draw() {
    const n=wb._sample(t), offset=wb._positions()/4, uv=wb._uvs()/4;
    const vertices=wb.HEAPF32.subarray(offset,offset+3*n);
    const points=new Float32Array(n*2);
    const scale=clip===2 ? 380 : 560;
    for (let i=0;i<n;i++) {
      points[i*2]=W/2+(vertices[i*3]-.5)*scale;
      points[i*2+1]=H*.84-(vertices[i*3+1]-.14)*scale;
    }
    ctx.clearRect(0,0,W,H);
    ctx.beginPath(); ctx.ellipse(W/2,H*.84,scale*.36,18,0,0,Math.PI*2);
    ctx.fillStyle='#0004'; ctx.fill();
    drawMesh(image,points,wb.HEAPF32.subarray(uv,uv+2*n));
    slider.value=t;
    time.value=t.toFixed(2)+' / '+duration.toFixed(2)+' s';
  }
  function setPlayback(enabled) {
    playing=enabled;
    play.textContent=enabled?'Pause':'Play';
    last=performance.now();
  }
  play.onclick=()=>setPlayback(!playing);
  slider.oninput=()=>{setPlayback(false); t=+slider.value; draw();};
  for (const button of clips) button.onclick=()=>{
    clip=+button.dataset.id;
    selectClip();
    for (const b of clips) b.setAttribute('aria-pressed',b===button);
    t=0; setPlayback(true); draw();
  };
  function tick(now) {
    if (playing) {
      t=(t+Math.max(0,now-last)/1000)%duration;
      draw();
    }
    last=now;
    requestAnimationFrame(tick);
  }
  draw(); requestAnimationFrame(tick);
}
start().catch(error=>{device.textContent=error.message; console.error(error);});

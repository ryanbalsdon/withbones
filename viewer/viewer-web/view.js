'use strict';
const canvas = document.querySelector('canvas'), ctx = canvas.getContext('2d');
const device = document.querySelector('#device');
const {width: W, height: H} = canvas;
const DEBRIS=0, RAIN=1;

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

// Particles are WithBones_Particle structs, read straight from its memory.
function drawParticles(wb, effect) {
  const count=wb._particle_count(effect), stride=wb._particle_stride()/4, first=wb._particles(effect)/4;
  const position=wb._particle_position()/4, colour=wb._particle_colour()/4, size=wb._particle_size()/4;
  for (let i=0;i<count;i++) {
    const p=wb.HEAPF32.subarray(first+i*stride,first+(i+1)*stride);
    const [r,g,b,a]=p.subarray(colour,colour+4);
    ctx.fillStyle=`rgb(${r*255} ${g*255} ${b*255} / ${a})`;
    ctx.beginPath(); ctx.arc(p[position],H-p[position+1],Math.max(p[size],0)/2,0,Math.PI*2);
    ctx.fill();
  }
}

// The effects need the image's pixels, which only the browser has decoded.
function copySkin(wb, image) {
  const {naturalWidth: width, naturalHeight: height} = image;
  const copy=Object.assign(document.createElement('canvas'),{width,height}).getContext('2d');
  copy.drawImage(image,0,0);
  wb.HEAPU8.set(copy.getImageData(0,0,width,height).data,wb._new_skin(width,height));
}

async function start() {
  const image=new Image();
  image.src='dino_red.png';
  const [wb,text]=await Promise.all([WithBones(),fetch('dino.json').then(r=>r.text()),image.decode()]);
  if (!wb.ccall('load_dino','number',['string'],[text])) throw Error('Cannot load dino.json');
  copySkin(wb,image);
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
    const left=wb._dino_left(), bottom=wb._dino_bottom();
    for (let i=0;i<n;i++) {
      points[i*2]=left+vertices[i*3];
      points[i*2+1]=H-(bottom+vertices[i*3+1]);
    }
    ctx.clearRect(0,0,W,H);
    ctx.beginPath(); ctx.ellipse(W/2,H*.84,wb._clip_scale()*.36,18,0,0,Math.PI*2);
    ctx.fillStyle='#0004'; ctx.fill();
    drawMesh(image,points,wb.HEAPF32.subarray(uv,uv+2*n));
    drawParticles(wb,DEBRIS); drawParticles(wb,RAIN);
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
  const explode=()=>wb._explode_dino(t);
  function toggleRain() {
    wb._toggle_rain();
    const button=document.querySelector('#rain');
    button.setAttribute('aria-pressed',button.getAttribute('aria-pressed')!=='true');
  }
  document.querySelector('#explode').onclick=explode;
  document.querySelector('#rain').onclick=toggleRain;
  addEventListener('keydown',event=>{
    if (event.repeat || event.ctrlKey || event.metaKey || event.altKey) return;
    if (event.key==='x') explode();
    if (event.key==='r') toggleRain();
  });
  function tick(now) {
    // Skip ahead no further than this if the tab was hidden.
    const delta=Math.min(Math.max(0,now-last)/1000,.1);
    if (playing) t=(t+delta)%duration;
    wb._advance(t,delta);
    draw();
    last=now;
    requestAnimationFrame(tick);
  }
  draw(); requestAnimationFrame(tick);
}
start().catch(error=>{device.textContent=error.message; console.error(error);});

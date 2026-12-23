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

// Text is upright rectangles of two triangles each. Copying them whole avoids the
// faint seam that clipping to triangles leaves on the diagonal.
function drawLetters(image, p, uv) {
  const {width, height} = image;
  for (let i=0;i<p.length;i+=12) {
    // The first corner is the lower left and the last is the upper right.
    const [left,bottom]=p.subarray(i,i+2), [right,top]=p.subarray(i+10,i+12);
    const [u,v]=uv.subarray(i,i+2), [U,V]=uv.subarray(i+10,i+12);
    ctx.drawImage(image,u*width,V*height,(U-u)*width,(v-V)*height,left,top,right-left,bottom-top);
  }
}

// The library draws the letters in white, so colour them here.
function copyLetters(wb) {
  const width=wb._letter_width(), height=wb._letter_height(), first=wb._letter_pixels();
  const copy=Object.assign(document.createElement('canvas'),{width,height}), ink=copy.getContext('2d');
  ink.putImageData(new ImageData(new Uint8ClampedArray(wb.HEAPU8.subarray(first,first+width*height*4)),width,height),0,0);
  const [r,g,b]=wb.HEAPF32.subarray(wb._letter_colour()/4,wb._letter_colour()/4+3);
  ink.globalCompositeOperation='source-in';
  ink.fillStyle=`rgb(${r*255} ${g*255} ${b*255})`;
  ink.fillRect(0,0,width,height);
  return copy;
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
  const [wb,text,font]=await Promise.all([WithBones(),fetch('dino.json').then(r=>r.text()),
    fetch('TitanOne-Regular.ttf').then(r=>r.arrayBuffer()),image.decode()]);
  const ttf=wb._new_buffer(font.byteLength);
  wb.HEAPU8.set(new Uint8Array(font),ttf);
  if (!wb.ccall('load_scene','number',['string','number'],[text,ttf])) throw Error('Cannot load the scene');
  const letters=copyLetters(wb);
  copySkin(wb,image);
  device.textContent='Canvas 2D';
  const slider=document.querySelector('input'), time=document.querySelector('output');
  const play=document.querySelector('#play'), clips=document.querySelectorAll('[data-id]');
  const rain=document.querySelector('#rain');
  let t=0, clip=1, playing=true, last=performance.now();
  let duration;
  const showRain=()=>rain.setAttribute('aria-pressed',!!wb._is_raining());
  function selectClip() {
    duration=wb._select_clip(clip);
    if (!(duration>0) && !wb._is_clock()) throw Error('Missing animation or invalid duration');
    // The clock never ends, so it has no timeline.
    slider.style.visibility=duration>0?'visible':'hidden';
    if (duration>0) slider.max=duration;
    showRain();
  }
  selectClip();
  function draw() {
    const n=wb._sample(t), offset=wb._positions()/4, uv=wb._uvs()/4;
    const vertices=wb.HEAPF32.subarray(offset,offset+3*n);
    const points=new Float32Array(n*2);
    const left=wb._subject_left(), bottom=wb._subject_bottom();
    for (let i=0;i<n;i++) {
      points[i*2]=left+vertices[i*3];
      points[i*2+1]=H-(bottom+vertices[i*3+1]);
    }
    ctx.clearRect(0,0,W,H);
    ctx.beginPath(); ctx.ellipse(W/2,H*.84,wb._shadow_radius(),18,0,0,Math.PI*2);
    ctx.fillStyle='#0004'; ctx.fill();
    const coordinates=wb.HEAPF32.subarray(uv,uv+2*n);
    if (wb._is_clock()) drawLetters(letters,points,coordinates);
    else drawMesh(image,points,coordinates);
    drawParticles(wb,DEBRIS); drawParticles(wb,RAIN);
    slider.value=t;
    time.value=duration>0 ? t.toFixed(2)+' / '+duration.toFixed(2)+' s' : '';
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
  const explode=()=>wb._explode_subject(t);
  function toggleRain() {
    wb._toggle_rain();
    showRain();
  }
  document.querySelector('#explode').onclick=explode;
  rain.onclick=toggleRain;
  addEventListener('keydown',event=>{
    if (event.repeat || event.ctrlKey || event.metaKey || event.altKey) return;
    if (event.key==='x') explode();
    if (event.key==='r') toggleRain();
  });
  function tick(now) {
    // Skip ahead no further than this if the tab was hidden.
    const delta=Math.min(Math.max(0,now-last)/1000,.1);
    if (playing) t=duration>0 ? (t+delta)%duration : t+delta;
    wb._advance(t,delta);
    draw();
    last=now;
    requestAnimationFrame(tick);
  }
  draw(); requestAnimationFrame(tick);
}
start().catch(error=>{device.textContent=error.message; console.error(error);});

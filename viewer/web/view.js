// Everything on screen comes from shared/interface.c, which the native viewer
// uses too. This file loads the assets, passes on input and draws with WebGL.
'use strict';
const canvas = document.querySelector('canvas');
const IMAGE_NONE=0, IMAGE_SKIN=1, IMAGE_DOT=2;

const vertexShader = `#version 300 es
in vec2 position, coordinate;
in vec4 colour;
uniform vec4 view;    // left, bottom, width and height
uniform vec2 offset;
out vec2 at;
out vec4 tint;
void main() {
  at = coordinate;
  tint = colour;
  gl_Position = vec4((position + offset - view.xy) / view.zw * 2.0 - 1.0, 0, 1);
}`;
const fragmentShader = `#version 300 es
precision mediump float;
in vec2 at;
in vec4 tint;
uniform sampler2D image;
out vec4 pixel;
void main() { pixel = texture(image, at) * tint; }`;

function startDrawing(wb) {
  const gl=canvas.getContext('webgl2',{alpha:false,antialias:true});
  if (!gl) throw Error('This page needs WebGL 2');
  const program=gl.createProgram();
  for (const [type,source] of [[gl.VERTEX_SHADER,vertexShader],[gl.FRAGMENT_SHADER,fragmentShader]]) {
    const shader=gl.createShader(type);
    gl.shaderSource(shader,source); gl.compileShader(shader); gl.attachShader(program,shader);
  }
  gl.linkProgram(program);
  if (!gl.getProgramParameter(program,gl.LINK_STATUS)) throw Error('Cannot build the shaders');
  gl.useProgram(program);
  const view=gl.getUniformLocation(program,'view'), offset=gl.getUniformLocation(program,'offset');

  // Positions have an unused z, so the shader skips every third number.
  const arrays=[['position',3,wb._positions],['coordinate',2,wb._coordinates],['colour',4,wb._colours]].map(([name,size,read])=>{
    const buffer=gl.createBuffer(), place=gl.getAttribLocation(program,name);
    gl.bindBuffer(gl.ARRAY_BUFFER,buffer);
    gl.enableVertexAttribArray(place);
    gl.vertexAttribPointer(place,Math.min(size,name==='position'?2:4),gl.FLOAT,false,size*4,0);
    return {buffer,size,read};
  });

  // Mesh colours are already multiplied by alpha, so textures have to be too.
  gl.enable(gl.BLEND);
  gl.blendFunc(gl.ONE,gl.ONE_MINUS_SRC_ALPHA);
  gl.pixelStorei(gl.UNPACK_PREMULTIPLY_ALPHA_WEBGL,true);
  const textures=Array.from({length:wb._image_count()},()=>gl.createTexture());
  const versions=textures.map(()=>0);

  function load(image, ...pixels) {
    gl.bindTexture(gl.TEXTURE_2D,textures[image]);
    gl.texImage2D(gl.TEXTURE_2D,0,gl.RGBA,...pixels);
    for (const [name,value] of [[gl.TEXTURE_MIN_FILTER,gl.LINEAR],[gl.TEXTURE_MAG_FILTER,gl.LINEAR],
                                [gl.TEXTURE_WRAP_S,gl.CLAMP_TO_EDGE],[gl.TEXTURE_WRAP_T,gl.CLAMP_TO_EDGE]])
      gl.texParameteri(gl.TEXTURE_2D,name,value);
  }
  function loadPixels(image, width, height, pixels) { load(image,width,height,0,gl.RGBA,gl.UNSIGNED_BYTE,pixels); }
  function updateTextImages() {
    textures.forEach((_,image)=>{
      const version=wb._image_version(image);
      if (version===versions[image]) return;
      versions[image]=version;
      const width=wb._image_width(image), height=wb._image_height(image), first=wb._image_bytes(image);
      loadPixels(image,width,height,wb.HEAPU8.subarray(first,first+width*height*4));
    });
  }

  function draw(count) {
    updateTextImages();
    gl.viewport(0,0,canvas.width,canvas.height);
    gl.clear(gl.COLOR_BUFFER_BIT);
    gl.uniform4f(view,wb._view_left(),wb._view_bottom(),wb._view_width(),wb._view_height());
    for (let i=0;i<count;i++) {
      const corners=wb._corner_count(i);
      if (!corners) continue;
      for (const {buffer,size,read} of arrays) {
        const first=read(i)/4;
        gl.bindBuffer(gl.ARRAY_BUFFER,buffer);
        gl.bufferData(gl.ARRAY_BUFFER,wb.HEAPF32.subarray(first,first+corners*size),gl.STREAM_DRAW);
      }
      gl.uniform2f(offset,wb._offset_x(i),wb._offset_y(i));
      gl.bindTexture(gl.TEXTURE_2D,textures[wb._picture_image(i)]);
      gl.drawArrays(gl.TRIANGLES,0,corners);
    }
  }
  return {draw,loadPixels,loadPicture:(image,picture)=>load(image,gl.RGBA,gl.UNSIGNED_BYTE,picture)};
}

// The effects need the image's pixels, which only the browser has decoded.
function copySkin(wb, image) {
  const {naturalWidth: width, naturalHeight: height} = image;
  const copy=Object.assign(document.createElement('canvas'),{width,height}).getContext('2d');
  copy.drawImage(image,0,0);
  const pixels=wb._new_buffer(width*height*4);
  wb.HEAPU8.set(copy.getImageData(0,0,width,height).data,pixels);
  wb._set_skin_pixels(pixels,width,height);
}

function listen(wb) {
  // Pointer events cover both the mouse and fingers. Only follow the first finger.
  function on(name, react) {
    canvas.addEventListener(name,event=>{
      if (!event.isPrimary) return;
      react(event);
      canvas.style.cursor=wb._is_pointer_on_control()?'pointer':'';
    });
  }
  on('pointermove',e=>wb._move_pointer(e.offsetX,e.offsetY));
  on('pointerdown',e=>{
    if (e.button!==0) return;
    canvas.setPointerCapture(e.pointerId);
    wb._press_pointer(e.offsetX,e.offsetY);
  });
  on('pointerup',e=>{
    if (e.button!==0) return;
    wb._release_pointer(e.offsetX,e.offsetY);
    // A lifted finger is no longer over anything.
    if (e.pointerType!=='mouse') wb._forget_pointer();
  });
  on('pointercancel',()=>wb._forget_pointer());
  on('pointerleave',()=>wb._forget_pointer());

  const keys={ArrowLeft:'<',ArrowRight:'>'};
  addEventListener('keydown',event=>{
    if (event.ctrlKey || event.metaKey || event.altKey || (event.repeat && !keys[event.key])) return;
    const key=keys[event.key] || event.key.toUpperCase();
    if (key.length!==1) return;
    wb._press_key(key.charCodeAt(0));
    if (key===' ' || keys[event.key]) event.preventDefault();
  });
}

async function loadImage(source) {
  const image=new Image();
  image.src=source;
  await image.decode();
  return image;
}

async function start() {
  const [wb,rig,font,skin,dot]=await Promise.all([WithBones(),fetch('dino.json').then(r=>r.text()),
    fetch('TitanOne-Regular.ttf').then(r=>r.arrayBuffer()),loadImage('dino_red.png'),loadImage('particle.png')]);
  const ttf=wb._new_buffer(font.byteLength);
  wb.HEAPU8.set(new Uint8Array(font),ttf);
  if (!wb.ccall('start','number',['string','number'],[rig,ttf])) throw Error('Cannot load the demo');
  copySkin(wb,skin);

  const screen=startDrawing(wb);
  screen.loadPixels(IMAGE_NONE,1,1,new Uint8Array([255,255,255,255]));
  screen.loadPicture(IMAGE_SKIN,skin);
  screen.loadPicture(IMAGE_DOT,dot);
  listen(wb);

  let last=performance.now();
  function tick(now) {
    // The page is measured in points and the canvas in pixels.
    const width=canvas.clientWidth, height=canvas.clientHeight, pixels=devicePixelRatio;
    if (canvas.width!==Math.round(width*pixels)) canvas.width=Math.round(width*pixels);
    if (canvas.height!==Math.round(height*pixels)) canvas.height=Math.round(height*pixels);
    wb._resize_interface(width,height,pixels);
    screen.draw(wb._next_frame((now-last)/1000));
    last=now;
    requestAnimationFrame(tick);
  }
  requestAnimationFrame(tick);
}
start().catch(error=>{document.querySelector('p').textContent=error.message; console.error(error);});

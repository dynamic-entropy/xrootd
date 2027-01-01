// Draw in a fixed coordinate system so the network scales with the hero.
const canvas = document.querySelector('canvas');
canvas.width = 1980;
canvas.height = 1500;
const ctx = canvas.getContext('2d');
ctx.scale(3,3);
ctx.translate(340,250);
const tau = 2 * Math.PI;
function dot(x,y,r,color) {
  ctx.fillStyle = color;
  ctx.beginPath();
  ctx.arc(x,y,r,0,tau);
  ctx.fill();
}
function glow(x,y,r,color) {
  const gradient = ctx.createRadialGradient(x,y,0,x,y,r);
  gradient.addColorStop(0,color);
  gradient.addColorStop(1,'transparent');
  dot(x,y,r,gradient);
}
glow(0,0,250,'#105fff85');
let seed = 43;
function random() {
  seed = seed * 16807 % 2147483647;
  return seed / 2147483647;
}
for(let i=0;i<800;i++){
  dot(random()*610-305,random()*470-235,random(), '#629fff66');
}
// Project tilted rings of points on a sphere with ripples along each latitude.
ctx.rotate(-0.38);
for(let row=0; row<=106;row++){
  const lat = (row/106-.5)*Math.PI;
  const count = Math.ceil(230*Math.cos(lat));
  for(let i=0;i<count;i++){
    const a = i*tau/count;
    const wave = lat + .105*Math.cos(lat)*Math.sin(4*a+5*lat);
    const depth = Math.cos(wave)*Math.sin(a);
    const x = 181*Math.cos(wave)*Math.cos(a);
    const y = 181*Math.sin(wave);
    const light = (1+Math.cos(7*wave+3*a))/2;
    ctx.globalAlpha = depth<0 ? .14 : .45+.52*light;
    dot(x,y,.75+.63*light,depth<0?'#377aff': 'hsl('+(178+38*(y+181)/362)+',98%,64%)');
  }
}
ctx.globalAlpha = 1;
ctx.rotate(.38);
// Each orbit carries a highlighted transfer path and luminous endpoints.
function orbit(angle,rx,ry,start,end,color){
  ctx.save();
  ctx.rotate(angle);
  for(const [from,to,alpha] of [[0,tau,'59'],[start,end,'ed']]){
    ctx.beginPath();
    ctx.ellipse(0,0,rx,ry,0,from,to);
    ctx.strokeStyle = color+alpha;
    ctx.lineWidth = .95;
    ctx.stroke();
  }
  for(const t of [start,end]){
    const x = rx*Math.cos(t), y = ry*Math.sin(t);
    glow(x,y,26,color);
    dot(x,y,5,color);
    dot(x,y,3,'white');
    ctx.beginPath();
    ctx.arc(x,y,10,0,tau);
    ctx.strokeStyle = color+'99';
    ctx.stroke();
  }
  ctx.restore();
}
orbit(-.34,291,91,.58,2.44,'#4cfaff');
orbit(.48,262,94,3.55,5.92,'#599aff');
orbit(-.99,244,117,1.3,3.08,'#379bff');

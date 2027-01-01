(() => {
  const canvas = document.querySelector('#earth');
  const ctx = canvas.getContext('2d');
  const button = document.querySelector('#motion');
  const rad = Math.PI / 180;
  const radius = 200;
  const tilt = 20 * rad;
  const { cos, sin } = Math;
  const point = (lon, lat) => [cos(lat)*sin(lon), sin(lat), cos(lat)*cos(lon)];
  ctx.scale(2, 2);
  ctx.translate(260, 250);

  // Rasterize the coastline once, in longitude/latitude coordinates.
  const texture = document.createElement('canvas');
  const width = texture.width = 2880;
  const height = texture.height = width / 2;
  const map = texture.getContext('2d');
  map.fillStyle = '#eef1f3';
  map.fillRect(0, 0, width, height);
  map.translate(width/2, height/2);
  map.scale(width/360, -width/360);
  map.fillStyle = '#8596aa';
  map.strokeStyle = '#586674';
  map.lineWidth = .23;
  for (const ring of coastline) {
    map.beginPath();
    for (const vertex of ring) map.lineTo(...vertex);
    map.closePath();
    map.fill();
    map.stroke();
  }
  map.strokeStyle = 'rgba(40,40,40,.16)';
  map.lineWidth = .2;
  map.beginPath();
  for (let degree = -180; degree <= 180; degree += 15) {
    map.moveTo(degree, -90);
    map.lineTo(degree, 90);
    map.moveTo(-180, degree);
    map.lineTo(180, degree);
  }
  map.stroke();
  const colors = new Uint32Array(map.getImageData(0, 0, width, height).data.buffer);

  // Inverse orthographic projection. Each pixel always samples the same
  // latitude, so only the longitude offset changes as the Earth rotates.
  const size = radius * 4;
  const sphere = ctx.createImageData(size, size);
  const pixels = new Uint32Array(sphere.data.buffer);
  const lookup = new Int32Array(pixels.length).fill(-1);
  for (let row = 0; row < size; row++) {
    const y = 1 - (row + .5) * 2 / size;
    for (let col = 0; col < size; col++) {
      const x = (col + .5) * 2 / size - 1;
      const z2 = 1 - x*x - y*y;
      if (z2 < 0) continue;
      const z = Math.sqrt(z2);
      const lat = Math.asin(y*cos(tilt) + z*sin(tilt));
      const lon = Math.atan2(x, z*cos(tilt) - y*sin(tilt));
      const v = Math.floor((.5 - lat/Math.PI) * height);
      const u = Math.floor((.5 + lon/(2*Math.PI)) * width);
      lookup[row*size + col] = v*width + u;
    }
  }
  const shade = ctx.createRadialGradient(-74,-86,4,0,0,radius);
  shade.addColorStop(0,'rgba(255,255,255,.48)');
  shade.addColorStop(.58,'rgba(255,255,255,0)');
  shade.addColorStop(.93,'rgba(40,40,40,.21)');
  shade.addColorStop(1,'rgba(40,40,40,.4)');

  function surface(rotation) {
    const shift = Math.round(rotation * width / (2*Math.PI)) % width;
    for (let i=0; i<lookup.length; i++) {
      const index = lookup[i];
      if (index < 0) continue;
      const u = index % width - shift;
      pixels[i] = colors[index - shift + (u < 0 ? width : u >= width ? -width : 0)];
    }
    ctx.putImageData(sphere, (canvas.width-size)/2, (canvas.height-size)/2);
    circle(0,0,radius,shade);
  }

  const sites = [
    ['CERN',6.05,46.23], ['SLAC',-122.2,37.42], ['Fermilab',-88.26,41.84],
    ['Tokyo',139.76,35.7], ['Melbourne',144.96,-37.8], ['',11.34,44.5],
    ['',-117.23,32.88], ['',-72.87,40.87], ['',-0.12,51.5], ['',4.9,52.37]
  ];
  const nodes = sites.map(([,lon,lat]) => point(lon*rad, lat*rad));
  const links = [[1,0],[2,0],[6,7],[7,8],[9,3],[3,4],[1,3],[4,6],[3,2],[5,4]];
  const routes = links.map(([a,b]) => {
    const start = nodes[a], end = nodes[b];
    const angle = Math.acos(start.reduce((sum,v,i) => sum + v*end[i],0));
    // Interpolate on the great circle, raising the midpoint above the globe.
    return Array.from({length:101}, (_, i) => {
      const t = i/100;
      const height = 1 + .18 * sin(Math.PI*t);
      return start.map((v,j) => height * (v*sin((1-t)*angle) + end[j]*sin(t*angle))/sin(angle));
    });
  });
  function circle(x,y,r,fill) {
    ctx.beginPath();
    ctx.arc(x,y,r,0,Math.PI*2);
    ctx.fillStyle = fill;
    ctx.fill();
  }
  function draw(time) {
    ctx.clearRect(-260,-250,520,500);
    const rotation = (40 + offset + time * .012) * rad;
    const c = cos(rotation), s = sin(rotation);
    function project([x,y,z]) {
      const depth = z*c - x*s;
      return [(x*c+z*s)*radius, (depth*sin(tilt)-y*cos(tilt))*radius, depth*cos(tilt)+y*sin(tilt)];
    }
    function line(points) {
      ctx.beginPath();
      let drawing = false;
      for (const p of points) {
        const [x,y,z] = project(p);
        if (z < 0 && x*x+y*y <= radius*radius) {
          drawing = false;
          continue;
        }
        if (drawing) ctx.lineTo(x,y);
        else ctx.moveTo(x,y);
        drawing = true;
      }
      ctx.stroke();
    }
    surface(rotation);
    ctx.lineWidth = 2;
    ctx.strokeStyle = '#183963';
    routes.forEach((route,i) => {
      line(route);
      const fraction = (time/2400 + i*.37) % 1;
      const pos = fraction * (route.length-1);
      const n = Math.floor(pos);
      const [x,y,z] = project(route[n].map((value,k) =>
        value + (route[n+1][k]-value) * (pos-n)));
      if (z > 0 || x*x+y*y > radius*radius) {
        circle(x,y,5.5,'#183963');
        circle(x,y,3.8,'#fff');
      }
    });

    const markers = nodes.map(project);
    for (const [x,y,z] of markers) {
      if (z <= 0) continue;
      circle(x,y,10,'rgba(40,40,40,.15)');
      circle(x,y,7.5,'#282828');
      circle(x,y,5.5,'white');
    }
    const labels = [];
    ctx.font = 'bold 16px system-ui, sans-serif';
    ctx.textAlign = 'center';
    ctx.lineJoin = 'round';
    ctx.strokeStyle = 'white';
    ctx.lineWidth = 5;
    markers.forEach(([x,y,z],i) => {
      const name = sites[i][0];
      if (!name || z < .18) return;
      const half = ctx.measureText(name).width/2 + 5;
      const top = y + (i === 0 || i === 1 ? 41 : -28);
      if (labels.some(l => Math.abs(l.x-x) < l.half+half && Math.abs(l.top-top) < 24)) return;
      if (markers.some(([a,b,d]) => d>0 && Math.abs(a-x) < half+9 && Math.abs(b-top) < 18)) return;
      labels.push({x,top,half});
      ctx.strokeText(name,x,top+6);
      ctx.fillStyle = '#282828';
      ctx.fillText(name,x,top+6);
    });
  }

  // Start directly, even when the browser doesn't support IntersectionObserver.
  const reduced = matchMedia('(prefers-reduced-motion: reduce)');
  let paused = reduced.matches;
  let visible = true;
  let offset = 0;
  let elapsed = 0;
  let last = 0;
  let frame;
  let drag = null;

  function tick(now) {
    if (now - last >= 30) {
      elapsed += now - last;
      last = now;
      draw(elapsed);
    }
    frame = requestAnimationFrame(tick);
  }
  function update() {
    cancelAnimationFrame(frame);
    button.textContent = paused ? 'Play' : 'Pause';
    button.setAttribute('aria-label', button.textContent + ' globe rotation');
    if (!paused && visible && !document.hidden && !drag) {
      last = performance.now();
      frame = requestAnimationFrame(tick);
    }
  }
  button.onclick = () => { paused = !paused; update(); };
  reduced.onchange = () => { paused = reduced.matches; update(); };
  document.addEventListener('visibilitychange', update);
  canvas.onpointerdown = event => {
    if (!event.isPrimary || event.button !== 0) return;
    canvas.setPointerCapture(event.pointerId);
    drag = { start: event.clientX, angle: offset };
    update();
  };
  canvas.onpointermove = event => {
    if (!drag || !event.isPrimary) return;
    offset = drag.angle + 180 * (event.clientX - drag.start) / canvas.clientWidth;
    draw(elapsed);
  };
  canvas.onlostpointercapture = () => { drag = null; update(); };
  draw(0);
  button.hidden = false;
  update();
  if ('IntersectionObserver' in window) {
    new IntersectionObserver(([entry]) => {
      visible = entry.isIntersecting;
      update();
    }).observe(canvas);
  }
})();

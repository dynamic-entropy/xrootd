(async function globe() {
  const canvas = document.querySelector('canvas');
  const ctx = canvas.getContext('2d');
  ctx.scale(2, 2);
  ctx.translate(300, 260);
  const rad = Math.PI / 180;
  const radius = 216;
  const tilt = 22 * rad;
  const cos = Math.cos, sin = Math.sin;
  const point = (lon, lat) => [cos(lat)*sin(lon), sin(lat), cos(lat)*cos(lon)];

  // Sample the public-domain Natural Earth 1:110m land polygons once.
  const path = new Path2D();
  const polygons = await fetch('coast.json').then(response => response.json());
  for (const ring of polygons) {
    path.moveTo(...ring[0]);
    for (const vertex of ring) path.lineTo(...vertex);
    path.closePath();
  }
  const land = [];
  const mask = document.createElement('canvas').getContext('2d');
  for (let lat = -89; lat < 90; lat += 1.15) {
    for (let lon = -180; lon < 180; lon += 1.15 / cos(lat * rad)) {
      if (mask.isPointInPath(path, lon, lat)) land.push(point(lon * rad, lat * rad));
    }
  }

  const grid = [];
  for (let lon = 0; lon < 180; lon += 15) {
    grid.push(Array.from({length:181}, (_, i) => point(lon*rad, i*2*rad)));
  }
  for (let lat = -75; lat <= 75; lat += 15) {
    grid.push(Array.from({length:181}, (_, i) => point(i*2*rad, lat*rad)));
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
      const height = 1 + .21 * sin(Math.PI*t);
      return start.map((v,j) => height * (v*sin((1-t)*angle) + end[j]*sin(t*angle))/sin(angle));
    });
  });
  const sea = ctx.createRadialGradient(-75,-80,15,0,0,radius);
  sea.addColorStop(0,'#fff');
  sea.addColorStop(.82,'#e1edf7');
  sea.addColorStop(1,'#c1d5e7');
  function circle(x,y,r,fill) {
    ctx.beginPath();
    ctx.arc(x,y,r,0,Math.PI*2);
    ctx.fillStyle = fill;
    ctx.fill();
  }
  function draw(time) {
    ctx.clearRect(-300,-260,600,520);
    const rotation = (46 + time * .004) * rad;
    const c = cos(rotation), s = sin(rotation);
    function project([x,y,z]) {
      const depth = z*c - x*s;
      return [(x*c+z*s)*radius, (depth*sin(tilt)-y*cos(tilt))*radius, depth*cos(tilt)+y*sin(tilt)];
    }
    function line(points, raised = false) {
      ctx.beginPath();
      let drawing = false;
      for (const p of points) {
        const [x,y,z] = project(p);
        if (z < 0 && !(raised && x*x+y*y > radius*radius)) {
          drawing = false;
          continue;
        }
        if (drawing) ctx.lineTo(x,y);
        else ctx.moveTo(x,y);
        drawing = true;
      }
      ctx.stroke();
    }
    ctx.shadowColor = '#33629933';
    ctx.shadowBlur = 55;
    circle(0,0,radius,sea);
    ctx.shadowBlur = 0;
    ctx.strokeStyle = '#8596aa55';
    ctx.lineWidth = .65;
    for (const curve of grid) line(curve);
    ctx.beginPath();
    for (const p of land) {
      const [x,y,z] = project(p);
      if (z <= 0) continue;
      const r = .69 + .87*z;
      ctx.moveTo(x+r,y);
      ctx.arc(x,y,r,0,Math.PI*2);
    }
    ctx.fillStyle = '#336299be';
    ctx.fill();
    routes.forEach((route,i) => {
      ctx.strokeStyle = '#336299af';
      ctx.lineWidth = 1.5;
      line(route,true);
      const [x,y,z] = project(route[Math.floor(time/42 + i*37)%100]);
      if (z > 0 || x*x+y*y > radius*radius) {
        circle(x,y,5,'#336299');
        circle(x,y,3,'white');
      }
    });
    nodes.forEach((node,i) => {
      const [x,y,z] = project(node);
      if (z < .02) return;
      circle(x,y,12,'#33629933');
      circle(x,y,7,'white');
      circle(x,y,5,'#173e6b');
    });
    // Keep labels above nearby markers, especially in Europe and California.
    const labels = [];
    nodes.forEach((node,i) => {
      const [x,y,z] = project(node);
      const name = sites[i][0];
      if (!name || z < .18) return;
      ctx.font = '600 14px system-ui';
      ctx.textAlign = 'center';
      const width = ctx.measureText(name).width+18;
      const offset = i === 1 ? 34 : -32;
      if (labels.some(label => Math.abs(label.x-x) < (label.width+width)/2+4 &&
          Math.abs(label.y-y-offset) < 28)) return;
      labels.push({x,y:y+offset,width});
      ctx.fillStyle = '#173e6b';
      ctx.beginPath();
      ctx.roundRect(x-width/2,y+offset-12,width,24,5);
      ctx.fill();
      ctx.fillStyle = 'white';
      ctx.fillText(name,x,y+offset+5);
    });
  }

  const button = document.querySelector('#motion');
  const reduced = matchMedia('(prefers-reduced-motion: reduce)');
  let paused = reduced.matches, visible = false, elapsed = 0, last = 0, frame;
  function animate(now) {
    if (now-last >= 32) {
      elapsed += Math.min(now-last,50);
      last = now;
      draw(elapsed);
    }
    frame = requestAnimationFrame(animate);
  }
  function update() {
    cancelAnimationFrame(frame);
    button.textContent = paused ? 'Play' : 'Pause';
    if (!paused && visible) frame = requestAnimationFrame(animate);
  }
  button.hidden = false;
  button.onclick = () => { paused = !paused; update(); };
  reduced.onchange = () => { paused = reduced.matches; update(); };
  draw(0);
  new IntersectionObserver(([entry]) => {
    visible = entry.isIntersecting;
    update();
  }).observe(canvas);
})();

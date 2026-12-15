// Builds the flat-pack button stand: node build.js
// Every part prints flat, with no supports. All sizes are in mm; change them here and run it again.
const fs = require("fs"), path = require("path"), out = __dirname;

const hole = 30.2, plate = 2, clip = 38, bezel = 35;   // buttons: hole, panel thickness at the hole, thinned area, outside
const inner = 85;                                       // between the sides (the Cardputer is 84 wide)
const slotW = 16.8, lip = 2.2, rest = 22, lean = 25;    // Cardputer slot: width, front lip, back rest, degrees back
const T = 3;                                            // panel thickness
const sideT = 6, grooveDepth = 3, border = 2.5;         // side thickness, groove depth, how far the sides stick out
const foot = 2;                                         // gap between the panels and the desk
const play = 0.15;                                      // space around a panel in its groove: bigger = looser

// ---------- Helpers ----------
const add=(p,d,k)=>[p[0]+d[0]*k,p[1]+d[1]*k];
const sub=(a,b)=>a.map((x,i)=>x-b[i]),dot=(a,b)=>a.reduce((s,x,i)=>s+x*b[i],0);
const cross=(a,b)=>[a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]];
const unit=a=>{const l=Math.hypot(...a);return a.map(x=>x/l)};
function offsetLine(a,b,d){const e=unit(sub(b,a)),n=[e[1],-e[0]];return[add(a,n,d),e]} // inward for clockwise
function meet([p,d],[q,e]){const c=d[0]*e[1]-d[1]*e[0],w=sub(q,p);return add(p,d,(w[0]*e[1]-w[1]*e[0])/c)}
function fromLines(L){return L.map((l,i)=>meet(L[(i+L.length-1)%L.length],l))}
const inset=(poly,d)=>fromLines(poly.map((p,i)=>offsetLine(p,poly[(i+1)%poly.length],d)));
const area2=p=>p.reduce((s,a,i)=>{const b=p[(i+1)%p.length];return s+a[0]*b[1]-a[1]*b[0]},0)/2;
function earclip(outer,holes){ // arrays of {p:[x,y],q:3d}; returns triangles of q
  if(area2(outer.map(a=>a.p))<0)outer=[...outer].reverse();
  let poly=[...outer];
  holes=holes.map(h=>area2(h.map(a=>a.p))>0?[...h].reverse():h);
  const X=(a,b,c)=>(b[0]-a[0])*(c[1]-a[1])-(b[1]-a[1])*(c[0]-a[0]);
  const hit=(a,b,c,d)=>X(a,b,c)*X(a,b,d)<-1e-12&&X(c,d,a)*X(c,d,b)<-1e-12;
  holes.sort((a,b)=>Math.max(...b.map(x=>x.p[0]))-Math.max(...a.map(x=>x.p[0])));
  holes.forEach((h,hi)=>{
    let best=null;
    const segs=[];for(const r of [poly,...holes.slice(hi)])r.forEach((a,i)=>segs.push([a.p,r[(i+1)%r.length].p]));
    h.forEach((a,i)=>poly.forEach((b,j)=>{const d=Math.hypot(...sub(a.p,b.p));if((!best||d<best.d)&&!segs.some(s=>hit(a.p,b.p,...s)))best={d,i,j}}));
    const r=[...h.slice(best.i),...h.slice(0,best.i+1)];
    poly=[...poly.slice(0,best.j+1),...r,...poly.slice(best.j)];
  });
  const T=[];
  while(poly.length>3){let done=false,pick=-1,q=-1;
    for(let i=0;i<poly.length;i++){const n=poly.length,a=poly[(i+n-1)%n].p,b=poly[i].p,c=poly[(i+1)%n].p;
      const x=X(a,b,c);if(x<1e-9)continue;
      if(poly.some(o=>o.p!==a&&o.p!==b&&o.p!==c&&X(a,b,o.p)>-1e-9&&X(b,c,o.p)>-1e-9&&X(c,a,o.p)>-1e-9&&Math.min(...[a,b,c].map(k=>Math.hypot(...sub(k,o.p))))>1e-7))continue;
      const s=x/Math.max(...[[a,b],[b,c],[c,a]].map(([m,n])=>Math.hypot(...sub(m,n))))**2;
      if(s>q){q=s;pick=i}}
    if(pick<0)throw Error("ear clip stuck");
    const n=poly.length;T.push([poly[(pick+n-1)%n].q,poly[pick].q,poly[(pick+1)%n].q]);poly.splice(pick,1)}
  T.push(poly.map(a=>a.q));return T}
function mesh(){const tris=[];return{tris,face(outer,holes,n){n=unit(n);const a=unit(cross(Math.abs(n[2])<.9?[0,0,1]:[1,0,0],n)),b=cross(n,a);
  const m=l=>l.map(q=>({p:[dot(q,a),dot(q,b)],q}));const T=earclip(m(outer),holes.map(m));
  const ar=T.reduce((s,x)=>s+dot(cross(sub(x[1],x[0]),sub(x[2],x[0])),n)/2,0),want=Math.abs(area2(m(outer).map(x=>x.p)))-holes.reduce((s,h)=>s+Math.abs(area2(m(h).map(x=>x.p))),0);
  if(Math.abs(ar-want)>.01)throw Error("face area "+ar+" vs "+want);tris.push(...T)},
 side(A,B,center){A.forEach((p,i)=>{const j=(i+1)%A.length;let ts=[[p,A[j],B[j]],[p,B[j],B[i]]];for(const x of ts){const c=x[0].map((_,k)=>(x[0][k]+x[1][k]+x[2][k])/3),n=cross(sub(x[1],x[0]),sub(x[2],x[0]));tris.push(dot(n,sub(center,c))<0?[x[0],x[2],x[1]]:x)}})}}}
function check(name,T){const k=p=>p.map(x=>(Math.round(x*1e4)/1e4+0)).join();const ed=new Map();let vol=0;
 for(const x of T){vol+=dot(x[0],cross(x[1],x[2]))/6;for(let i=0;i<3;i++){const a=k(x[i])+"|"+k(x[(i+1)%3]);ed.set(a,(ed.get(a)||0)+1)}}
 let bad=0;for(const[a,c]of ed){const[x,y]=a.split("|");if(c!==1||ed.get(y+"|"+x)!==1)bad++}
 const all=T.flat();console.log(name,[0,1,2].map(i=>(Math.max(...all.map(p=>p[i]))-Math.min(...all.map(p=>p[i]))).toFixed(1)).join(" x "),"mm,",T.length,"triangles, bad edges",bad+",",(vol/1000).toFixed(1),"cm3")}
function stl(name,T){check(name,T);const mn=[0,1,2].map(i=>Math.min(...T.flat().map(p=>p[i])));const b=Buffer.alloc(84+T.length*50);b.writeUInt32LE(T.length,80);let o=84;
 for(const x of T){for(const f of[...unit(cross(sub(x[1],x[0]),sub(x[2],x[0]))),...x.flatMap(p=>sub(p,mn))]){b.writeFloatLE(f,o);o+=4}o+=2}fs.writeFileSync(path.join(out,name),b)}

// ---------- The side view: x = front to back, y = up ----------
const t = lean * Math.PI / 180, u = [Math.sin(t), Math.cos(t)], v = [Math.cos(t), -Math.sin(t)];
const P0 = add([39, 52], u, -lip);                           // front bottom corner of the Cardputer
const at2 = (a, b) => add(add(P0, v, a), u, b);              // a = toward its back, b = up along it
const A = [0, 0], B = [0, 22], C = [36, 52], D = [90, 0], Y = [0, foot];
const se = unit(sub(C, B)), sn = [se[1], -se[0]];            // along the button panel, and into the box
const F0 = at2(-T, -T), RT = at2(slotW + T, rest);
const bd = unit(sub(D, RT)), bn = [bd[1], -bd[0]];
const L = {                                                  // [point, direction] of each face
  frontOut: [A, [0, 1]], frontIn: [[T, 0], [0, 1]], bottom: [Y, [1, 0]],
  slopeOut: [B, se], slopeIn: [add(B, sn, T), se], floorFront: [F0, u],
  backOut: [RT, bd], backIn: [add(RT, bn, T), bd], restRear: [RT, u], floorUnder: [F0, v],
};
const N1 = meet(L.slopeIn, L.frontIn);
const depthK = dot(sub(F0, B), sn);
const nominal = {
  front: [[0, foot], B, N1, [T, foot]],
  buttons: [B, meet(L.slopeOut, L.floorFront), F0, add(F0, sn, T - depthK), N1],
  floor: [F0, at2(-T, lip), at2(0, lip), P0, at2(slotW, 0), at2(slotW, -T)],
  rest: [at2(slotW, -T), at2(slotW, rest), RT, at2(slotW + T, -T)],
  back: [RT, meet(L.backOut, L.bottom), meet(L.backIn, L.bottom), meet(L.backIn, L.restRear)],
};
const panels = {};
for (const k in nominal) panels[k] = inset(nominal[k], play / 3);
// One groove that takes all five panels
const gp = [[0, foot], B, meet(L.slopeOut, L.floorFront), at2(-T, lip), at2(0, lip), P0, at2(slotW, 0), at2(slotW, rest), RT,
  meet(L.backOut, L.bottom), meet(L.backIn, L.bottom), meet(L.backIn, L.restRear), at2(slotW + T, -T),
  meet(L.floorUnder, L.slopeIn), N1, [T, foot]];
const groove = inset(gp, -play * 2 / 3);
// The sides stick out a little past the panels, like an arcade cabinet
const sideLines = [[A, B], [B, C], [add(C, se, 2.6), at2(slotW, rest)], [at2(slotW, rest), RT], [RT, D]].map(([a, b]) => offsetLine(a, b, -border));
const side = fromLines([...sideLines, offsetLine(D, A, 0)]);
const bars = [[9.5, 8], [75, 8], [58, 30]];

// ---------- Parts ----------
const at = (poly, z) => poly.map(p => [p[0], p[1], z]);
function wallFace(m, a, b, z0, z1, holes) { const e = unit(sub(b, a)); m.face([[...a, z0], [...b, z0], [...b, z1], [...a, z1]], holes, [-e[1], e[0], 0]); }
function prism(poly, len, holesOn = {}) {                    // holesOn: edge number -> loops
  const m = mesh();
  m.face(at(poly, 0), [], [0, 0, -1]); m.face(at(poly, len), [], [0, 0, 1]);
  poly.forEach((a, i) => wallFace(m, a, poly[(i + 1) % poly.length], 0, len, holesOn[i] || []));
  return m;
}
const ring = (c, r, n = 48) => Array.from({ length: n }, (_, i) => [c[0] + r * Math.cos(i / n * 2 * Math.PI), c[1] + r * Math.sin(i / n * 2 * Math.PI)]);
const len = inner + 2 * (grooveDepth - 0.2);                 // 0.2 shorter than the grooves at each end
const gap = (inner - 2 * bezel) / 3, off = (len - inner) / 2;
const centers = [gap + bezel / 2, inner - gap - bezel / 2].map(z => z + off);

function buttonPanel() {
  const p = panels.buttons, a = p[0], inA = p[4], t2 = dot(sub(inA, a), sn);   // real thickness
  const s = (dot(sub(inA, B), se) + dot(sub(p[3], B), se)) / 2;
  const mid = add(add(B, se, s), sn, dot(sub(a, B), sn));
  const circ = (r, d, z) => ring([0, 0], r, 96).map(([x, y]) => [...add(add(mid, se, x), sn, d), z + y]);
  const m = prism(p, len, { 0: centers.map(z => circ(hole / 2, 0, z)), 3: centers.map(z => circ(clip / 2, t2, z)) });
  for (const z of centers) {
    const c = d => [...add(mid, sn, d), z];
    m.face(circ(clip / 2, plate, z), [circ(hole / 2, plate, z)], [...sn, 0]);
    m.side(circ(hole / 2, 0, z), circ(hole / 2, plate, z), c(1));
    m.side(circ(clip / 2, plate, z), circ(clip / 2, t2, z), c((plate + t2) / 2));
  }
  console.log("button recess to panel edges:", (s - dot(sub(inA, B), se) - clip / 2).toFixed(1), (dot(sub(p[3], B), se) - s - clip / 2).toFixed(1), "thickness", t2.toFixed(2));
  return { tris: m.tris, mid };
}
function backPanel() {
  const p = panels.back, c = add(p[0], bd, 34), t2 = dot(sub(p[2], p[1]), bn), z = 21;
  const rect = d => [[-7, -5], [7, -5], [7, 5], [-7, 5]].map(([s, w]) => [...add(add(c, bd, s), bn, d), z + w]);
  const m = prism(p, len, { 0: [rect(0)], 2: [rect(t2)] });
  m.side(rect(0), rect(t2), [...add(c, bn, t2 / 2), z]);
  return m.tris;
}
function sidePart() {                                        // the left side, groove up
  const m = mesh(), holes = bars.map(c => ring(c, 1.7));
  m.face(at(side, 0), holes.map(h => at(h, 0)), [0, 0, -1]);
  m.face(at(side, sideT), [at(groove, sideT), ...holes.map(h => at(h, sideT))], [0, 0, 1]);
  m.face(at(groove, sideT - grooveDepth), [], [0, 0, 1]);
  side.forEach((a, i) => wallFace(m, a, side[(i + 1) % side.length], 0, sideT, []));
  const g = [...groove].reverse();
  g.forEach((a, i) => wallFace(m, a, g[(i + 1) % g.length], sideT - grooveDepth, sideT, []));
  holes.forEach((h, k) => m.side(at(h, 0), at(h, sideT), [...bars[k], sideT / 2]));
  return m.tris;
}
const barHalf = 4.5;
function barPart(c) {
  const sq = [[-1, -1], [-1, 1], [1, 1], [1, -1]].map(([x, y]) => [c[0] + x * barHalf, c[1] + y * barHalf]), h = ring(c, 1.35), dp = 13;
  const m = mesh();
  for (const [z, zi, s] of [[0, dp, -1], [inner, inner - dp, 1]]) {
    m.face(at(sq, z), [at(h, z)], [0, 0, s]); m.face(at(h, zi), [], [0, 0, s]); m.side(at(h, z), at(h, zi), [...c, (z + zi) / 2]);
  }
  sq.forEach((a, i) => wallFace(m, a, sq[(i + 1) % 4], 0, inner, []));
  return m.tris;
}

// ---------- Lay each part flat and save it ----------
const map = (T, f) => T.map(x => x.map(f));
// Turns a panel so that the face looking along `n` (in the side view) lies on the bed
const layFlat = (T, n) => { const e = unit(n), w = [-e[1], e[0]]; return map(T, p => [p[2], p[0] * w[0] + p[1] * w[1], -(p[0] * e[0] + p[1] * e[1])]); };
const fixTurn = T => { let s = 0; for (const x of T) s += dot(x[0], cross(x[1], x[2])); if (s < 0) throw Error("inside out"); return T; };
const bp = buttonPanel(), raw = {
  front: prism(panels.front, len).tris, buttons: bp.tris, floor: prism(panels.floor, len).tris,
  rest: prism(panels.rest, len).tris, back: backPanel(),
};
const left = sidePart(), right = map(left, p => [-p[0], p[1], p[2]]).map(x => [x[0], x[2], x[1]]);
const flat = {
  "side-left": left, "side-right": right,
  "front": layFlat(raw.front, [-1, 0]), "buttons": layFlat(raw.buttons, [-sn[0], -sn[1]]), "slot-floor": layFlat(raw.floor, [-u[0], -u[1]]),
  "back-rest": layFlat(raw.rest, v), "back": layFlat(raw.back, [-bn[0], -bn[1]]),
  "bars-x3": [0, 1, 2].flatMap(i => map(barPart([0, 0]), p => [p[2], p[0] + i * 14, p[1]])),
};
fs.mkdirSync(out, { recursive: true });
for (const k in flat) stl(k + ".stl", fixTurn(flat[k]));

// ---------- Fit checks, by sampling the side view every 0.1 mm ----------
const inside = (p, poly) => { let c = false; poly.forEach((a, i) => { const b = poly[(i + 1) % poly.length]; if ((a[1] > p[1]) !== (b[1] > p[1]) && p[0] < (b[0] - a[0]) * (p[1] - a[1]) / (b[1] - a[1]) + a[0]) c = !c; }); return c; };
const shapes = { ...panels, cardputer: [at2(.05, .05), at2(.05, 54), at2(16.05, 54), at2(16.05, .05)] };
bars.forEach((c, i) => shapes["bar" + i] = [[-1, -1], [-1, 1], [1, 1], [1, -1]].map(([x, y]) => [c[0] + x * barHalf, c[1] + y * barHalf]));
// a button's body: 30 mm wide, 36 mm deep
shapes.buttonBody = [[-15.1, 3], [15.1, 3], [15.1, 36], [-15.1, 36]].map(([s, d]) => add(add(bp.mid, se, s), sn, d));
const clash = {};
for (let x = -5; x < 100; x += .1) for (let y = -2; y < 110; y += .1) {
  const hit = Object.keys(shapes).filter(k => inside([x, y], shapes[k]));
  if (hit.length > 1) clash[hit.join("+")] = (clash[hit.join("+")] || 0) + .01;
  for (const k of hit) if (k in panels && !inside([x, y], groove)) clash[k + " outside groove"] = (clash[k + " outside groove"] || 0) + .01;
  if (inside([x, y], groove) && !inside([x, y], side)) clash["groove past side"] = 1;
}
console.log("clashes (mm2):", JSON.stringify(clash));
module.exports = { raw, left, side, bars, barPart, panels, len, off, at2, u, v, P0, bp, sn, se, ring, centers, map, add };

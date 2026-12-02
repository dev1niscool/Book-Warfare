import test from 'node:test';
import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import {createHash} from 'node:crypto';
import {inflateSync} from 'node:zlib';
import {CampusReader} from '../src/campus-codec.js';
import {decodeCampusCollision} from '../src/campus-collision.js';

const nativePath = new URL('../../Content/Campus/Survey.bwm', import.meta.url);
const publicPath = new URL('../public/campus/', import.meta.url);
const asset = name => readFileSync(new URL(name, publicPath));
const brickIds = new Set([0, 1, 2, 3, 4, 19]);
const concreteIds = new Set([31, 32, 33, 34]);
const glassIds = new Set([11,12,39,40,41]);
// Frame centres and test rays from the simulator's photographed Mather elevations.
const matherProbes = [
  ['Flagg accessory',126.425,351.19,0,1,0,1.25,concreteIds],
  ['Cowperthwaite glazed booth',142.15,253.15,.34,-.94,.45,1.25,glassIds],
  ['west dining end',95.525,333.08,-.943,-.334,0,3.2,brickIds],
  ['dining-hall glazing',110.37,346.2,-.336,.942,.65,4.1,glassIds],
  ['dining-hall base',110.37,346.2,-.336,.942,-.52,.13,concreteIds],
  ['tower west stair',137.205,333.62,-.985,-.174,1.38,37.7,glassIds],
  ['tower west wall',137.205,333.62,-.985,-.174,-3,37.7,concreteIds],
];
function sampleMather(region,a,b,c,mat) {
  const minX=Math.min(a[0],b[0],c[0]), maxX=Math.max(a[0],b[0],c[0]);
  const minY=Math.min(a[2],b[2],c[2]), maxY=Math.max(a[2],b[2],c[2]);
  if (maxX<9000 || minX>15100) return;
  matherProbes.forEach(([name,x,z,nx,nz,u,y],i) => {
    if (minY>y*100 || maxY<y*100 || minX>(x+u*nz+2)*100 || maxX<(x+u*nz-2)*100) return;
    const local=[a,b,c].map(([east,south,height])=>[(east/100-x)*nz-(south/100-z)*nx,height/100,(east/100-x)*nx+(south/100-z)*nz]);
    const [p,q,r]=local;
    const h=q[1]-p[1], k=r[1]-p[1], s=q[0]-p[0], t=r[0]-p[0], det=s*k-t*h;
    if (Math.abs(det)<1e-6) return;
    const ab=((u-p[0])*k-(y-p[1])*t)/det, ac=((y-p[1])*s-(u-p[0])*h)/det;
    if (ab<0 || ac<0 || ab+ac>1) return;
    const d=p[2]+ab*(q[2]-p[2])+ac*(r[2]-p[2]);
    if (d>=-.8 && d<=2 && d>region.probes[i].depth) region.probes[i]={depth:d,mat};
  });
}

// East, south, elevation in centimetres. The 513-3 low range crosses x=180m
// into the adjacent tile. The standalone 513-4 tower rises above those roofs.
function includeSection(tx, tz) {
  return ((tx === 0 || tx === 1) && tz === 1) || (tx === -4 && tz === -7) || (tx === -2 && tz === 0);
}
const lowellHeights = [
  [-107.598,3.408,0], [-106.988,2.038,.333], [-106.5,.942,.833], [-105.89,-.429,1.025],
  [-102.636,-7.737,1.30], [-100.195,-13.218,.675], [-97.754,-18.699,.061],
  [-135.923,-11.722,.50], [-145.069,-8.023,.601], [-149.95,2.939,.046],
];
function lowellFloor(floors, a, b, c) {
  if (Math.min(a[2], b[2], c[2])>200 || Math.max(a[0], b[0], c[0]) < -15100 || Math.min(a[0], b[0], c[0]) > -9700) return;
  const dx=b[0]-a[0], dz=b[1]-a[1], ex=c[0]-a[0], ez=c[1]-a[1];
  const det = dx*ez-dz*ex;
  if (Math.abs(det)<1) return;
  lowellHeights.forEach(([x,z,expected],i) => {
    const ox=x*100-a[0], oz=z*100-a[1];
    const s=(ox*ez-oz*ex)/det, t=(dx*oz-dz*ox)/det;
    if (s<0 || t<0 || s+t>1) return;
    const y=(a[2]+s*(b[2]-a[2])+t*(c[2]-a[2]))/100;
    if (y<expected+.45) floors[i]=Math.max(floors[i],y);
  });
}
const clocks = [[-335.38742,73.32934],[-333.7484,66.34185],[-328.39996,74.96835],[-326.76096,67.98086]];
const currierNormal = [11.912,-7.269], frontWidth = Math.hypot(...currierNormal);
const nx = currierNormal[0]/frontWidth, nz = currierNormal[1]/frontWidth;
const currierProbes = [0,1,2].flatMap(bay => [.124,.65].map(q => (bay-1.5+q)*frontWidth/3));

function quadDetail(region, vertices, mat) {
  for (const [x,z,y] of vertices) {
    if (y>2945 && Math.hypot(x+63290,z+121890)<60) {
      region.moorsTip = Math.max(region.moorsTip,y);
      if (mat === 14) region.moorsGold = true;
    }
  }
  const local = vertices.map(([east,south,h]) => {
    const dx = east/100+693.9445, dz = south/100+1204.918;
    return [dx*nz-dz*nx, h/100, dx*nx+dz*nz];
  });
  if (local.some(p=>Math.abs(p[0])>16 || Math.abs(p[2])>3)) return;
  const [a,b,c]=local, u=b.map((v,i)=>v-a[i]), v=c.map((v,i)=>v-a[i]);
  const det=u[0]*v[1]-v[0]*u[1];
  if (Math.abs(det)<.0001) return;
  currierProbes.forEach((x,i)=>{
    const dx=x-a[0],dy=6.7-a[1];
    const s=(dx*v[1]-dy*v[0])/det, t=(u[0]*dy-u[1]*dx)/det;
    if (s<0||t<0||s+t>1) return;
    const depth=a[2]+s*u[2]+t*v[2];
    if (depth>region.currier[i].depth) region.currier[i]={depth,mat};
  });
}
function record(region, a, b, c, material) {
  const x = (a[0]+b[0]+c[0])/3, z = (a[1]+b[1]+c[1])/3, y = (a[2]+b[2]+c[2])/3;
  if (x < -60000) { quadDetail(region,[a,b,c],material); return; }
  if (x < -32000 && x > -34000 && y > 2250 && y < 2660) {
    clocks.forEach(([cx,cz],i) => {
      if (Math.hypot(x/100-cx,z/100-cz,y/100-24.666)<1.42) region.clocks[i].add(material);
    });
    return;
  }
  if (y > 4300 && Math.hypot(x-8691,z-25468)<85) {
    region.dunsterTip = Math.max(region.dunsterTip,a[2],b[2],c[2]);
  }
  sampleMather(region,a,b,c,material);
  if (x < 9400 || x > 18200 || z < 24900 || z > 35450 || y < 130) return;
  region.triangles.push([material,...a,...b,...c].join(','));
  const u = a.map((p, i) => b[i]-p), v = a.map((p, i) => c[i]-p);
  const nx = u[1]*v[2]-u[2]*v[1], nz = u[2]*v[0]-u[0]*v[2], ny = u[0]*v[1]-u[1]*v[0];
  const area = Math.hypot(nx, nz, ny)/20000;
  if (Math.abs(ny) > .15*Math.hypot(nx, nz)) return;
  if (x > 13500 && x < 16200 && z > 32700 && z < 34700 && y > 2200 && y < 5300) {
    region.tower[material] = (region.tower[material] || 0) + area;
  } else if (y < 1800) {
    region.lowRise[material] = (region.lowRise[material] || 0) + area;
  }
}
const region = () => ({triangles: [], tower: {}, lowRise: {}, dunsterTip:0, moorsTip:0, moorsGold:false,
  currier: currierProbes.map(()=>({depth:-Infinity,mat:-1})), probes:matherProbes.map(()=>({depth:-Infinity,mat:-1})),
  clocks:clocks.map(()=>new Set()),
  floors:lowellHeights.map(()=>0)});
function readNative() {
  const data = inflateSync(readFileSync(nativePath).subarray(8));
  let off = 16 + 4*data.readUInt32LE(0);
  const result = region();
  for (let i = 0; i < data.readUInt32LE(4); i++) {
    const tx = data.readInt32LE(off), tz = data.readInt32LE(off+4), sections = data.readUInt32LE(off+8);
    off += 12;
    for (let j = 0; j < sections; j++) {
      const mat = data.readUInt32LE(off), nv = data.readUInt32LE(off+4), ni = data.readUInt32LE(off+8);
      const vertices = off + 12, indices = vertices + nv*16;
      const lowellCollision = mat===255 && tx===-1 && (tz===-1 || tz===0);
      if (lowellCollision || (mat !== 255 && includeSection(tx,tz))) {
        const vertex = i => {
          const start = vertices + 16*data.readUInt32LE(indices + i*4);
          return [data.readInt32LE(start), data.readInt32LE(start+4), data.readInt32LE(start+8)];
        };
        for (let k=0; k<ni; k+=3) {
          const a=vertex(k), b=vertex(k+1), c=vertex(k+2);
          if (lowellCollision) lowellFloor(result.floors,a,b,c);
          else record(result,a,b,c,mat);
        }
      }
      off = indices + ni*4;
    }
  }
  return result;
}
function readBrowser() {
  const result = region();
  function mesh(r) {
    const tx=r.i32(), tz=r.i32(), nv=r.u32(), ni=r.u32(), bits=r.u32();
    const p=r.array(Int16Array, nv*3);
    r.array(Int8Array,nv*3);
    const material=r.array(Uint8Array,nv), ix=r.array(bits===2?Uint16Array:Uint32Array,ni);
    if (!includeSection(tx,tz)) return;
    const vertex=i=>[tx*18000+9000+p[i*3],tz*18000+9000+p[i*3+2],p[i*3+1]];
    for (let k=0;k<ni;k+=3) record(result,vertex(ix[k]),vertex(ix[k+1]),vertex(ix[k+2]),material[ix[k]]);
  }
  const base = new CampusReader(new Uint8Array(inflateSync(asset('overview.bc'))), 'BWO2');
  const count = base.u32();
  for (let i=0; i<count; i++) mesh(base);
  base.finish();
  for (const tile of JSON.parse(asset('campus.json')).tiles) {
    if (!includeSection(tile.x,tile.z) || !tile.file) continue;
    const detail = new CampusReader(new Uint8Array(inflateSync(asset(tile.file))), 'BWT2');
    mesh(detail); detail.finish();
  }
  return result;
}
function area(materials, ids) {
  return Object.entries(materials).reduce((sum,[n,value])=>sum+(ids.has(Number(n))?value:0),0);
}
const native = readNative(), web = readBrowser();
test('Mather retains its precast tower, glazed openings and brick low range in both campus packages', () => {
  // Compare each vertex and material across the entire complex, including
  // both streamable tiles and the large faces in the browser overview.
  assert.ok(native.triangles.length > 4000);
  assert.equal(web.triangles.length, native.triangles.length);
  const digest = triangles => createHash('sha256').update(triangles.sort().join('\n')).digest('hex');
  assert.equal(digest(web.triangles), digest(native.triangles));
  assert.ok(area(native.tower,concreteIds)>700, 'concrete on tower elevations, square metres');
  assert.ok(area(native.tower,glassIds)>80, 'tower window area, square metres');
  assert.ok(area(native.tower,brickIds)<1, 'the upper tower has no brick cladding');
  assert.ok(area(native.lowRise,brickIds)>100, 'brown brick infill on the low-rise wings');
  assert.ok(area(native.tower,new Set([35,36,37]))>200,'warm exposed-aggregate panels on the tower');
  for (const result of [native,web]) {
    matherProbes.forEach(([name,,,,,,,materials],i) => {
      assert.ok(materials.has(result.probes[i].mat), name+' has material '+result.probes[i].mat);
    });
  }
});


test('the Currier entrance, Moors and Dunster finials and four Eliot clock faces survive the bake', () => {
  for (const result of [native,web]) {
    for (const [i,hit] of result.currier.entries()) {
      if (i%2) {
        assert.ok(Math.abs(hit.depth-.29)<.025 && brickIds.has(hit.mat), 'Currier brick pier');
      } else {
        assert.ok(Math.abs(hit.depth-.08)<.025 && [11,12,39,40,41].includes(hit.mat), 'Currier recessed glass');
      }
    }
    assert.ok(result.moorsGold && result.moorsTip>=3114, 'Pforzheimer’s gilded finial and iron crest');
    assert.ok(result.dunsterTip>=4600, 'Dunster pennant terminal');
    for (const colours of result.clocks) {
      assert.ok(colours.has(42) && colours.has(43), 'Eliot clock retains white enamel and the silver-grey hands');
    }
  }
});

test('collision follows the Leverett and New Quincy posts and recessed bays', () => {
  const campus=decodeCampusCollision(new Uint8Array(inflateSync(asset('collision.bc'))));
  const rays=[
    [[48.724,1.50,166.912],[.337,-.942],4.65],
    [[48.724,4.10,166.912],[.337,-.942],3.19],
    [[46.300,1.50,166.045],[.337,-.942],3.17],
    [[30.064,2.95,20.518],[.915,.403],1.33],
    [[30.064,4.40,20.518],[.915,.403],2.91],
    [[18.121,1.40,47.669],[.915,.403],4.04],
  ];
  for (const [[x,y,z],[dx,dz],expected] of rays) {
    const t=campus.traceSegment(x,y,z,x+dx*6,y,z+dz*6);
    assert.ok(t!==null && Math.abs(t*6-expected)<.14, 'ray to facade at '+[x,y,z]+' reached '+(t===null?'open space':(t*6).toFixed(3)));
  }
});

test('both Lowell stairs, the west ramp and the arch landing have surveyed playable heights', () => {
  const campus=decodeCampusCollision(new Uint8Array(inflateSync(asset('collision.bc'))));
  for (const [i,[x,z,expected]] of lowellHeights.entries()) {
    const browserFloor=campus.groundAt(x,z,expected);
    assert.ok(Math.abs(browserFloor-expected)<.024, 'browser floor at '+[x,z]+' is '+browserFloor);
    assert.ok(Math.abs(native.floors[i]-expected)<.024, 'native floor at '+[x,z]+' is '+native.floors[i]);
    assert.equal(campus.canMove(x,z,browserFloor,.24),true,'headroom at '+[x,z]);
  }
});

test('Mather entry admits a standing player from Cowperthwaite Street to the planted court', () => {
  const campus=decodeCampusCollision(new Uint8Array(inflateSync(asset('collision.bc'))));
  const length=Math.hypot(35.16,12.59), tx=35.16/length, tz=12.59/length;
  const at=(u,d)=>[124.79+tx*u-tz*d,248.76+tz*u+tx*d];
  const waypoints=[at(21.55,-5.8),at(21.55,20),[142.9,297.8]];
  let h=0;
  for (let i=1;i<waypoints.length;i++) {
    const [x,z]=waypoints[i-1], dx=waypoints[i][0]-x, dz=waypoints[i][1]-z;
    const n=Math.ceil(Math.hypot(dx,dz)/.12);
    for (let j=0;j<=n;j++) {
      const east=x+dx*j/n, south=z+dz*j/n;
      h=campus.groundAt(east,south,h);
      assert.ok(campus.canMove(east,south,h,.42),'walkable capsule at '+[east,south]);
    }
  }
  const [x,z]=at(21.55,6.1);
  const top=campus.traceSegment(x,1.5,z,x,6,z);
  assert.ok(top!==null && Math.abs(1.5+4.5*top-5.34)<.15, 'registered underside of Mather’s residential wing');
});

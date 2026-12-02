"""Pack the shipped centimetre survey for WebGL. Authoring requires NumPy.

All render triangles are preserved. The global overview and local detail tiles
are disjoint, so streaming a tile never replaces surfaces under the player.
"""
import hashlib
import json
from pathlib import Path
import re
import struct
import zlib
import numpy as np
from export_campus import P, PAVEMENT

ROOT = Path(__file__).resolve().parents[1]
DEST = ROOT / 'web/public/campus'
SURVEY = ROOT / 'Content/Campus'
GRID = 600  # collision buckets, centimetres


def compress(path, raw):
    payload = zlib.compress(raw, 9)
    path.write_bytes(payload)
    return len(payload)


def block(ranges):
    return struct.pack('<I', len(ranges)) + b''.join(ranges)


def delta_stream(values):
    values=np.asarray(values,dtype='<i4').ravel()
    delta=np.diff(values,prepend=np.int32(0))
    zigzag=((delta<<1)^(delta>>31)).astype('<u4')
    return zigzag.view('u1').reshape(-1,4).T.tobytes()


def main():
    DEST.mkdir(parents=True, exist_ok=True)
    source=(SURVEY/'Survey.bwm').read_bytes()
    manifest=json.loads((SURVEY/'Survey.json').read_bytes())
    assert hashlib.sha256(source).hexdigest()==manifest['sha256']
    raw=zlib.decompress(source[8:])
    nc,nt,trees,_=struct.unpack_from('<4I',raw)
    offset=16
    colors=np.frombuffer(raw,'u1',4*nc,offset).reshape(-1,4)[:,:3].tolist()
    offset+=4*nc
    coarse=[]; catalogue=[]; collision=[]; coll_flags=[]
    nbase=ndetail=0
    ground_ids = {P[key] for key in PAVEMENT}
    terrain_collision = {P[key]: 1 for key in ('ground', 'green', 'turf')}
    terrain_collision[P['water']] = 2
    terrain_collision.update({P[key]: 3 for key in ('road', 'concrete', 'brick walk', 'earth path', 'aggregate')})

    for _ in range(nt):
        tx,tz,groups=struct.unpack_from('<iiI',raw,offset); offset+=12
        base_vertices=[]; base_i=[]; fine_vertices=[]; fine_i=[]
        bounds=[]
        for _ in range(groups):
            mat,nv,ni=struct.unpack_from('<III',raw,offset);offset+=12
            v=np.frombuffer(raw,'<i4',4*nv,offset).reshape(-1,4);offset+=nv*16
            indices=np.frombuffer(raw,'<u4',ni,offset).reshape(-1,3);offset+=ni*4
            if mat==255 or mat in terrain_collision:
                # 0 building shell, 1 walk/park, 2 water, 3 paved bridge/walk.
                kind=0 if mat==255 else terrain_collision[mat]
                collision.append(v[indices,:3].copy())
                coll_flags.append(np.full(len(indices),kind,dtype='u1'))
            if mat==255: continue
            pts=v[indices,:3].astype('float32')*.01
            twice_area=np.linalg.norm(np.cross(pts[:,1]-pts[:,0],pts[:,2]-pts[:,0]),axis=1)
            # Glass, divided-light sashes, sills, little cornices and ornaments stream near eye level.
            near=(mat not in ground_ids)&(twice_area<5.0)
            # Preserve tall, delicate tower shapes in the skyline.
            near&=~((pts[:,:,2].min(axis=1)>22)&(twice_area>.75))
            bounds.append(v[:,:3].min(axis=0)); bounds.append(v[:,:3].max(axis=0))
            for sel,vs,isets in ((~near,base_vertices,base_i),(near,fine_vertices,fine_i)):
                if not sel.any():continue
                used,inv=np.unique(indices[sel],return_inverse=True)
                xyz=v[used,:3]
                xyz=xyz[:,[0,2,1]]-np.array([tx*18000+9000,0,tz*18000+9000],dtype='int32')
                assert xyz.min()>=-32768 and xyz.max()<=32767
                normal=v[used,3].astype('<u4').view('i1').reshape(-1,4)[:,[0,2,1]]
                vl=np.empty(len(used),dtype=[('p','<i2',3),('n','i1',3),('m','u1')])
                vl['p']=xyz; vl['n']=normal;vl['m']=mat
                isets.append(inv.astype('u4').reshape(-1)+sum(len(a) for a in vs));vs.append(vl)

        def geom(vs,isets):
            if not vs:return b'',0
            verts=np.concatenate(vs);tri=np.concatenate(isets)
            bits=2 if len(verts)<65536 else 4
            # Separate attribute streams keep padding out of transfer and CPU->GPU copies.
            h=struct.pack('<iiIII',tx,tz,len(verts),len(tri),bits)
            data=h+verts['p'].astype('<i2').tobytes()+verts['n'].tobytes()+verts['m'].tobytes()+tri.astype('<u'+str(bits)).tobytes()
            return data,len(tri)//3
        base,b=geom(base_vertices,base_i);nbase+=b
        if base: coarse.append(base)
        detail,n=geom(fine_vertices,fine_i);ndetail+=n
        name=f'{tx}_{tz}.bt'
        bnd=np.array(bounds)
        entry=dict(x=tx,z=tz,box=[round(float(a)/100,2) for a in [bnd[:,0].min(),bnd[:,1].min(),bnd[:,0].max(),bnd[:,1].max()]])
        if detail:
            entry['file']=name;entry['bytes']=compress(DEST/name,b'BWT2'+detail)
        catalogue.append(entry)
    assert len(raw)-offset==trees*16
    trees_bytes=raw[offset:]
    pattern=r'\{(-?\d+),\s*(-?\d+),\s*(-?\d+),\s*EStreetHead::(\w+),\s*(\d+)\}'
    lamps=[struct.pack('<iihBB',int(x),int(z),int(yaw),['Cobra','Acorn','Teardrop'].index(kind),int(head))
           for x,z,yaw,kind,head in re.findall(pattern,(ROOT/'Source/BookWarfare/BWCampusFixturesData.inl').read_text())]
    furn=compress(DEST/'furniture.bc',b'BWF2'+struct.pack('<II',trees,len(lamps))+trees_bytes+b''.join(lamps))
    overview=compress(DEST/'overview.bc',b'BWO2'+block(coarse))

    tri=np.concatenate(collision)
    flags=np.concatenate(coll_flags)
    # A single complete collider is available on every spawn/teleport. An offline
    # spatial index avoids a CPU stall when building the first frame on a phone.
    verts,fi=np.unique(tri.reshape(-1,3),axis=0,return_inverse=True)
    vp=verts.view('<i4').reshape(-1,3)[:,[0,2,1]].copy()
    faces=fi.reshape(-1,3).astype('<u4')
    mincell=tri[:,:,:2].min(axis=1)//GRID;maxcell=tri[:,:,:2].max(axis=1)//GRID
    mn=mincell.min(axis=0);mx=maxcell.max(axis=0);w,h=(mx-mn+1)
    cols=mincell-mn; ends=maxcell-mn
    idx=[]; refs=[]
    for dz in range(int((ends[:,1]-cols[:,1]).max())+1):
        jj=np.flatnonzero(cols[:,1]+dz<=ends[:,1])
        for dx in range(int((ends[jj,0]-cols[jj,0]).max())+1):
            sub=jj[cols[jj,0]+dx<=ends[jj,0]]
            idx.append((cols[sub,1]+dz)*w+cols[sub,0]+dx);refs.append(sub)
    keys=np.concatenate(idx); all_refs=np.concatenate(refs); order=np.lexsort((all_refs,keys)); vals=all_refs[order].astype('<u4')
    starts=np.concatenate(([0],np.cumsum(np.bincount(keys,minlength=w*h)))).astype('<u4')
    hdr=struct.pack('<IIIIiiiII',len(vp),len(faces),len(vals),GRID,int(mn[0]),int(mn[1]),0,int(w),int(h))
    # Float conversion to metres happens once at load, rather than in every footstep.
    coll=compress(DEST/'collision.bc',b'BWC3'+hdr+delta_stream(vp.T)+delta_stream(faces)+delta_stream(starts)+delta_stream(vals)+flags.tobytes())
    report=dict(version=2,source=manifest['sha256'],colors=colors,tiles=catalogue,baseBytes=overview,collisionBytes=coll,
                furnitureBytes=furn,baseTriangles=nbase,detailTriangles=ndetail,collisionTriangles=len(faces),
                trees=trees,lamps=len(lamps),heads=sum(struct.unpack('<iihBB',l)[-1] for l in lamps),
                venues=[dict(name=v['name'],x=v['east_cm']/100,y=0,z=v['south_cm']/100,radius=v['radius_cm']/100) for v in manifest['venues']])
    assert nbase+ndetail==manifest['visible_triangles'] and len(lamps)==1124 and report['heads']==1221
    (DEST/'SOURCES.md').write_bytes((SURVEY/'SOURCES.md').read_bytes())
    (DEST/'Survey.json').write_bytes((SURVEY/'Survey.json').read_bytes())
    (DEST/'campus.json').write_text(json.dumps(report,separators=(',',':'))+'\n')
    print(f'{nbase:,} overview + {ndetail:,} detail triangles. {overview:,} + {coll:,} + {furn:,} initial bytes. '
          f'{sum(t.get("bytes",0) for t in catalogue):,} streamed bytes; {len(vals):,} grid references.')

if __name__=='__main__':main()

"""Build the optional native UE surface stream from the pinned simulator authoring data."""
import argparse
import hashlib
import io
import json
import re
import struct
import subprocess
import tempfile
import zlib
from pathlib import Path

import export_campus as campus

ROOT = Path(__file__).resolve().parents[1]
ART = ROOT / 'Art/CampusSurfaces'
SURVEY = ROOT / 'Content/Campus'
RECORD = struct.Struct('<IH4B6f')


def source_photographs(source):
    """Use only explicit assignments from each photographic credit to its derived map."""
    result = {}
    for category in ('houses', 'yard-facade-depth', 'corridor-landmarks', 'yard-monuments'):
        folder = source / 'assets/references' / category
        for ref in json.loads((folder/'sources.json').read_text()):
            license_url = ref.get('license_url') or ref.get('licenseUrl') or ref.get('license', '')
            license_url=license_url.replace('http://creativecommons.org/', 'https://creativecommons.org/')
            if 'creativecommons.org/' not in license_url:
                continue
            materials = ref.get('materials', ref.get('rectified_materials', []))
            if category == 'yard-monuments':
                materials = {
                    'widener-front.webp':['widener-door','widener-sash','widener-relief'],
                    'church-yard.webp':['church-banner-0','church-banner-1','church-banner-2'],
                }.get(ref['file'], [])
                materials = ['assets/monuments/'+stem+'.webp' for stem in materials]
            for name in materials:
                path = (source/name if name.startswith('assets/') else folder/name).resolve().relative_to(source)
                result[path.as_posix()] = dict(author=ref.get('author') or ref.get('creator') or ref.get('credit'),
                    source=ref['source'], license=license_url, adaptation=ref.get('changes') or ref.get('adaptation')
                    or 'Cropped and rectified against the surveyed elevation.')
    return result


def photo_name(path):
    return 'T_' + re.sub('[^A-Za-z0-9]+','_',Path(path).stem).strip('_')


def roughness(path):
    stem = Path(path).stem
    if ('glass' in stem or stem in ('quincy-windows','concrete-end')): return .24
    if 'sash' in stem or 'grid' in stem: return .42
    if 'door' in stem or 'lantern' in stem: return .51
    return .82


def read_surfaces(path=SURVEY/'Surfaces.bws'):
    packed = Path(path).read_bytes()
    assert packed[:4] == b'BWS1'
    data = zlib.decompress(packed[8:])
    assert len(data) == struct.unpack_from('<I',packed,4)[0]
    f = io.BytesIO(data)
    def get(fmt):
        return struct.unpack(fmt, f.read(struct.calcsize(fmt)))
    survey_sha1 = f.read(20).hex()
    photos = []
    for _ in range(get('<I')[0]):
        name = f.read(get('<B')[0]).decode('ascii')
        photos.append((name, get('<f')[0]))
    sections = {}
    for _ in range(get('<I')[0]):
        x,z,material,count=get('<iiII')
        key=(x,z,material)
        assert key not in sections
        sections[key]=list(RECORD.iter_unpack(f.read(RECORD.size*count)))
    assert f.tell()==len(data)
    return survey_sha1, photos, sections


def capture(source, temp, faces_file, uv_file):
    import numpy as np
    from PIL import Image
    report = json.loads((SURVEY/'Survey.json').read_text())
    assert subprocess.check_output(['git','-C',source,'rev-parse','HEAD'],text=True).strip()==report['source_revision']
    raw = zlib.decompress((SURVEY/'Survey.bwm').read_bytes()[8:])
    refs=source_photographs(source)
    result = {}
    def collect(faces, info, keep, groups, tiles, mats):
        materials = info['materials']
        paths = sorted(set(materials) & refs.keys())
        ids = np.array([paths.index(p) if p in paths else -1 for p in materials], dtype=np.int16)
        uv = np.memmap(uv_file,'<f4','r').reshape(-1,6)
        if len(uv)!=len(faces): raise ValueError('Original UV corner stream does not match geometry')
        original=np.flatnonzero(keep)
        sections=[]
        count = {p:0 for p in paths}
        for group in groups:
            if mats[group[0]]==255: continue
            face_ids=original[group]
            pos=np.flatnonzero(face_ids<len(faces))
            if not len(pos): continue
            photo_ids=ids[faces['texture'][face_ids[pos]]]
            eligible=photo_ids>=0
            pos=pos[eligible]; photo_ids=photo_ids[eligible]
            if not len(pos): continue
            src=face_ids[pos]
            corners=np.asarray(uv[src])
            assert np.isfinite(corners).all() and np.abs(corners).max()<10000
            records=np.empty(len(src),dtype=[('position','<u4'),('photo','<u2'),('colour','u1',4),('uv','<f4',6)])
            assert records.itemsize==RECORD.size
            records['position']=pos; records['photo']=photo_ids
            records['colour'][:,:3]=faces['rgb'][src]; records['colour'][:,3]=255; records['uv']=corners
            x,z=tiles[group[0]]; sections.append(struct.pack('<iiII',x,z,mats[group[0]],len(src))+records.tobytes())
            for j,n in zip(*np.unique(photo_ids,return_counts=True)): count[paths[j]]+=int(n)
        body=bytearray(hashlib.sha1(raw).digest()+struct.pack('<I',len(paths)))
        for path in paths:
            key=photo_name(path).encode('ascii')
            body+=struct.pack('<B',len(key))+key+struct.pack('<f',roughness(path))
        body+=struct.pack('<I',len(sections))+b''.join(sections)
        result.update(body=body,counts=count)
    olddata,oldheader=campus.DATA,campus.HEADER
    try:
        campus.DATA=temp/'survey'; campus.HEADER=temp/'venues.inl'
        campus.bake(source,faces_file,collect)
        assert campus.digest(campus.DATA/'Survey.bwm')==report['sha256'], 'Original survey parity check failed'
    finally:
        campus.DATA,campus.HEADER=olddata,oldheader
    photo_dir=ART/'Photos'; photo_dir.mkdir(parents=True,exist_ok=True)
    catalogue={}
    for path,n in result['counts'].items():
        key=photo_name(path)
        if key in catalogue: raise ValueError('Ambiguous photographic filename: '+key)
        with Image.open(source/path) as original:
            image=original.convert('RGB'); image.thumbnail((1024,1024),Image.Resampling.LANCZOS)
            image.save(photo_dir/(key+'.png'),optimize=True)
        catalogue[key]=dict(path=path,triangles=n,**refs[path])
    (SURVEY/'SurfaceSources.json').write_text(json.dumps(catalogue,indent=2,ensure_ascii=False)+'\n')
    body=result['body']
    (SURVEY/'Surfaces.bws').write_bytes(b'BWS1'+struct.pack('<I',len(body))+zlib.compress(body,9))


def verify():
    # Only the standard library is needed to audit the checked-in release.
    raw=zlib.decompress((SURVEY/'Survey.bwm').read_bytes()[8:])
    fingerprint,photos,sections=read_surfaces()
    assert fingerprint==hashlib.sha1(raw).hexdigest()
    colors,nt,_,_=struct.unpack_from('<4I',raw)
    offset=16+colors*4
    checked=set(); counts=[0]*len(photos)
    # These two independent landmarks have different registrations: a full door
    # at Widener and a small tilted crop of a larger image in the Mather stair.
    reference={
        ('T_widener_door',(5524,-30933,1000)):(0.,0.),
        ('T_widener_door',(5524,-30933,482)):(0.,1.),
        ('T_widener_door',(5251,-30997,1000)):(1.,0.),
        ('T_concrete_end',(13699,33395,805)):(.547,.172),
        ('T_concrete_end',(13663,33596,931)):(.711,.134),
    }
    found=set()
    for _ in range(nt):
        x,z,ng=struct.unpack_from('<iiI',raw,offset);offset+=12
        for _ in range(ng):
            material,nv,ni=struct.unpack_from('<III',raw,offset);offset+=12
            key=(x,z,material); vertices=offset; indices=offset+nv*16; offset=indices+ni*4
            if key not in sections: continue
            assert material!=255
            checked.add(key); previous=-1
            for ordinal,photo,r,g,b,a,*uv in sections[key]:
                assert previous<ordinal<ni//3 and a==255 and all(abs(val)<10000 for val in uv)
                assert 0<=photo<len(photos); counts[photo]+=1; previous=ordinal
                name=photos[photo][0]
                if name in ('T_widener_door','T_concrete_end'):
                    for j,idx in enumerate(struct.unpack_from('<3I',raw,indices+ordinal*12)):
                        corner=(name,struct.unpack_from('<3i',raw,vertices+idx*16))
                        if corner in reference and all(abs(a-b)<.0005 for a,b in zip(reference[corner],uv[2*j:2*j+2])):
                            found.add(corner)
    assert len(checked)==len(sections) and found==reference.keys()
    credits=json.loads((SURVEY/'SurfaceSources.json').read_text())
    for i,(name,r) in enumerate(photos):
        assert .1<r<1 and name in credits and counts[i]==credits[name]['triangles']>0
        assert credits[name]['license'].startswith('https://creativecommons.org/')
        assert (ART/'Photos'/(name+'.png')).read_bytes()[:8]==b'\x89PNG\r\n\x1a\n'
    for family in ('Brick','Stone','Slate','Board','Aggregate','Lawn','Asphalt','Paving','Water','Neutral'):
        for usage in ('Base','Normal','RMA'):
            file=ART/'Maps'/f'T_{family}_{usage}.png'
            data=file.read_bytes()
            assert data[:8]==b'\x89PNG\r\n\x1a\n' and struct.unpack_from('>II',data,16)==(256,256)
    assert {'T_widener_door','T_church_banner_0','T_concrete_end','T_currier_glass','T_new_quincy_brick'}<=set(credits)
    print(f'Verified {len(photos)} licensed photographic materials on {sum(counts):,} source-registered triangles in {len(sections)} survey sections.')


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source',type=Path,nargs='?')
    parser.add_argument('--faces',type=Path); parser.add_argument('--uv',type=Path); parser.add_argument('--verify',action='store_true')
    args=parser.parse_args()
    if not args.verify:
        if not args.source: parser.error('supply simulator checkout or --verify')
        with tempfile.TemporaryDirectory() as folder:
            temp=Path(folder); source=args.source.resolve()
            faces=args.faces or temp/'faces'; uv=args.uv or temp/'uv'
            if not args.faces:
                subprocess.run(['node','--max-old-space-size=7000',str(ROOT/'Tools/extract_facades.mjs'),source,faces,uv],check=True)
            capture(source,temp,faces,uv)
    verify()

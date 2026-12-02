"""Bake the Harvard walkthrough into the native sport's static, centimetre-scale world.

A normal game build uses the checked-in binary. Verification only needs the
Python standard library. Re-authoring needs the source checkout listed in
SOURCES.md, Node, NumPy, Shapely >= 2.1, SciPy and Pillow.
"""
import argparse
import hashlib
import json
import math
from pathlib import Path
import re
import shutil
import struct
import subprocess
import tempfile
import zlib

ROOT = Path(__file__).resolve().parents[1]
DATA = ROOT / "Content" / "Campus"
HEADER = ROOT / "Source" / "BookWarfare" / "BWCampusVenues.inl"
PALETTE = {
    'umber': '58413c', 'brownstone': '875d50', 'crimson brick': '9f5c4e', 'warm brick': 'bb7c64',
    'terracotta': 'c29278', 'granite': 'a99e91', 'limestone': 'd2c6ae', 'ivory': 'ece4cf',
    'charcoal': '393d40', 'slate': '58626b', 'pewter': '7c8486', 'blue glass': '466676',
    'teal glass': '597775', 'lamplight': 'e9b971', 'amber': 'b78e53', 'verdigris': '628b7e',
    'cream siding': 'd6c7a6', 'sandstone': 'c4aa89', 'pale slate': '97a9ab', 'deep red': '794b4a',
    'ground': '90916f', 'green': '7e9d70', 'turf': '86a976', 'water': '568f9e',
    'ripple': '86afad', 'road': '62656b', 'concrete': 'c1bbac', 'brick walk': 'b5917e',
    'earth path': 'aa987d', 'aggregate': 'b8af98', 'road paint': 'd5bf87',
    # Architectural concrete has separate material ids from masonry and paving.
    'concrete shadow': '77766f', 'concrete weathered': '98968c',
    'concrete board-formed': 'b6b2a5', 'concrete pale': 'cecbbf',
    'aggregate ochre': '9e8066', 'aggregate warm': 'a88c73', 'aggregate buff': 'b39b82',
    'bronze frame': '625349',
    'smoked glass': '414a50', 'gray glass': '59656c', 'muted glass': '78817e',
    'white enamel': 'faf9f5', 'silver gray': 'b5b4ad',
}
NAMES = list(PALETTE)
P = {k: i for i, k in enumerate(NAMES)}
ARCHITECTURAL_CONCRETE = ('concrete shadow', 'concrete weathered', 'concrete board-formed', 'concrete pale')
EXPOSED_AGGREGATE = ('aggregate ochre', 'aggregate warm', 'aggregate buff')
HOUSE_JOINERY = ('charcoal', 'slate', 'pewter', 'granite', 'amber', 'sandstone', 'limestone', 'bronze frame', 'ivory')
HOUSE_BRICK = ('umber', 'brownstone', 'crimson brick', 'warm brick', 'terracotta', 'deep red')
HOUSE_GLASS = ('smoked glass', 'gray glass', 'blue glass', 'teal glass', 'muted glass')
PAVEMENT = ('ground', 'green', 'turf', 'water', 'ripple', 'road', 'concrete', 'brick walk', 'earth path', 'aggregate', 'road paint')


def house_surface_family(path, house_key):
    stem = Path(path).stem.lower()
    if path == 'assets/textures/eliot-clock-face.webp':
        return ('white enamel', 'ivory', 'silver gray', 'granite', 'pewter', 'slate', 'amber')
    if path == 'assets/houses/new-quincy-brick.webp':
        return HOUSE_BRICK
    if house_key.startswith('mather'):
        # On the measured tower ends this photograph is cropped exclusively
        # to the small stairwell lights behind the concrete jambs.
        if path == 'assets/houses/concrete-end.webp':
            return HOUSE_GLASS
        if 'aggregate' in house_key:
            return EXPOSED_AGGREGATE
        if house_key == 'mather/solid':
            return HOUSE_JOINERY
        if 'concrete' in stem or 'concrete' in house_key or 'precast' in house_key:
            return ARCHITECTURAL_CONCRETE
        if 'brick' in stem or 'brick' in house_key:
            return HOUSE_BRICK
        if any(tag in (stem + ' ' + house_key) for tag in ('glazing', 'glass', 'ribbon', 'lobby')):
            return HOUSE_GLASS
    if path == 'assets/river-east-fronts/mather-brick.webp':
        return HOUSE_BRICK
    if path in ('assets/textures/concrete.webp', 'assets/textures/facade-concrete.webp',
                'assets/east-house-details/board-concrete.webp',
                'assets/river-east-fronts/mather-concrete.webp'):
        return ARCHITECTURAL_CONCRETE
    return None


# These seeds come from the walkthrough's sourced outdoor viewpoints. The final
# centre may slide within its courtyard to give all roles an unobstructed ring.
VENUES = [
    ('Tercentenary Theatre', (54, -371)), ('Old Yard', (-46, -390)),
    ('Kirkland Court', (-325, -3.5)), ('Eliot Courtyard', (-387, 90.5)),
    ('Lowell Courtyard', (-140, -11.4)), ('Winthrop Courts', (-146, 111.2)),
    ('Quincy Courtyard', (-15.9, 57.4)), ('Dunster Courtyard', (42.2, 276.7)),
    ('Leverett Lawn', (24.5, 209.5)), ('Radcliffe Quadrangle', (-611, -1205)),
    ('Radcliffe Yard', (-506.6, -665.8)), ('Cambridge Common', (-364.1, -657.0)),
]


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def native_venues(venues):
    return '// Generated from the certified clearings in Content/Campus/Survey.json.\n' + ''.join(
        '    {TEXT("%s"), FVector(%d, %d, 0), %.1ff},\n' %
        (v['name'], v['east_cm'], v['south_cm'], v['radius_cm']) for v in venues)


def verify():
    data = (DATA / 'Survey.bwm').read_bytes()
    report = json.loads((DATA / 'Survey.json').read_text())
    assert data[:4] == b'BWM1' and hashlib.sha256(data).hexdigest() == report['sha256']
    raw = zlib.decompress(data[8:])
    assert len(raw) == struct.unpack_from('<I', data, 4)[0]
    offset = 0

    def read(fmt):
        nonlocal offset
        values = struct.unpack_from(fmt, raw, offset)
        offset += struct.calcsize(fmt)
        return values

    colors, tiles, trees, buildings = read('<4I')
    assert 0 < colors < 255 and 0 < tiles <= 400 and trees > 8000 and buildings > 2000
    offset += colors * 4
    visible = blocking = 0
    seen = set()
    for _ in range(tiles):
        x, y, groups = read('<iiI')
        assert (x, y) not in seen and 0 < groups <= colors + 1
        seen.add((x, y))
        for _ in range(groups):
            material, vertices, indices = read('<III')
            assert material < colors or material == 255
            assert 0 < vertices <= 500000 and 0 < indices <= 2500000 and indices % 3 == 0
            offset += vertices * 16
            # Check all referenced vertex ids, including the last tile, without numpy.
            refs = struct.iter_unpack('<I', memoryview(raw)[offset:offset + indices*4])
            assert all(v[0] < vertices for v in refs)
            offset += indices*4
            if material == 255:
                blocking += indices // 3
            else:
                visible += indices // 3
    for _ in range(trees):
        _, _, height, radius, trunk, variant, _ = read('<iiHHHBB')
        assert 150 <= height < 7000 and 25 <= radius < 3500 and trunk > 0 and 0 <= variant <= 4
    assert offset == len(raw)
    assert report['visible_triangles'] == visible and report['collision_triangles'] == blocking
    assert tiles == report['tiles'] and trees == report['trees'] and buildings == report['source_footprints']
    assert HEADER.read_text() == native_venues(report['venues'])
    assert len(set(v['name'] for v in report['venues'])) == len(VENUES)
    for v in report['venues']:
        assert 650 <= v['radius_cm'] <= 1200 and v['radius_cm'] + 90 <= v['clearance_cm']
    print(f"Verified {tiles} tiles, {visible:,} visible triangles, {blocking:,} collision triangles, "
          f"{trees:,} trees, and {len(VENUES)} certified clearings.")


def bake(source, faces_path, native_surface_writer=None):
    import numpy as np
    import shapely
    from PIL import Image
    from scipy.spatial import cKDTree
    from shapely.geometry import Polygon, LineString

    world = json.loads((source / 'assets/world.json').read_bytes())
    lawns = json.loads((source / 'assets/environment/lawns.json').read_bytes())
    info = json.loads(Path(str(faces_path) + '.json').read_bytes())
    face_type = np.dtype([('p', '<f4', (3, 3)), ('texture', '<u2'), ('rgb', 'u1', 3),
                          ('flags', 'u1'), ('sample', 'u1', 2)])
    faces = np.fromfile(faces_path, face_type)
    assert len(faces) == sum(info['totals'].values())
    rgb = faces['rgb'].astype('float32')
    geometry = faces['p'].copy()
    face_area2 = np.linalg.norm(np.cross(geometry[:,1]-geometry[:,0], geometry[:,2]-geometry[:,0]),axis=1)
    palette = np.array([tuple(bytes.fromhex(hexcode)) for hexcode in PALETTE.values()], dtype='uint8')
    weight = np.array([.9, 1.1, .8])
    def palette_match(colors, choices):
        ids = np.array([P[key] for key in choices], dtype='uint8')
        nearest = cKDTree(palette[ids] * weight).query(colors * weight)[1]
        return ids[nearest]
    texture_files = set()
    swatches = {}
    house_keys = info.get('houseKeys', [''] * len(info['materials']))
    if len(house_keys) != len(info['materials']):
        raise ValueError('House material catalogue does not match texture ids')
    for texid, name in enumerate(info['materials']):
        if not name: continue
        path = source / name
        if not path.is_file():
            raise FileNotFoundError(f'Unresolved authored material {name}')
        if name not in swatches:
            with Image.open(path) as image:
                size = 128 if name == 'assets/textures/eliot-clock-face.webp' else 32
                swatches[name] = np.array(image.convert('RGB').resize((size,size), Image.Resampling.BILINEAR))
        bitmap = swatches[name]
        # Use the median wall colour on broad planes. Small glass, slate and timber
        # details retain colour variation from their authored UV coordinates.
        pick = np.flatnonzero(faces['texture'] == texid)
        u, v = (faces['sample'][pick].astype('uint16') * len(bitmap) // 256).T
        median = np.median(bitmap, axis=(0,1))
        detail = np.where((face_area2[pick] < 3)[:,None], .6, .1)
        detail[(faces['flags'][pick] & 2) != 0] = .95
        rgb[pick] *= (detail * bitmap[v,u] + (1-detail) * median) / 255
        texture_files.add(name)
    # Most buildings use a common twenty-colour palette. Preserve source
    # material identity on authored House walls even when their RGBs overlap.
    surface_mat = palette_match(rgb, NAMES[:20])
    mather_counts = {}
    for texid, (name, house_key) in enumerate(zip(info['materials'], house_keys)):
        if name == 'assets/houses/leverett-grid.webp' and house_key.startswith('leverett/'):
            pick = np.flatnonzero(faces['texture'] == texid)
            uv = faces['sample'][pick].astype('float32') / 256
            u, v = uv[:, 0] * 660, uv[:, 1] * 250
            glazed = np.zeros(len(pick), dtype=bool)
            for left,top,right,bottom in ((240,114,286,183),(300,105,424,209),(435,113,477,177)):
                glazed |= (u>left) & (u<right) & (v>top) & (v<bottom)
            i = pick[glazed]
            surface_mat[i] = palette_match(rgb[i], HOUSE_GLASS)
            continue
        if name == 'assets/houses/quincy-windows.webp' and house_key.startswith('quincy/'):
            pick = np.flatnonzero((faces['texture'] == texid) & ((faces['flags'] & 2) != 0))
            if len(pick):
                surface_mat[pick] = palette_match(rgb[pick], HOUSE_GLASS)
            continue
        # The 64 Linnaean Street entrance uses one registered photo swatch for
        # three folded bays. Its left 24.7% is glazing and the projecting part is brick.
        if name == 'assets/houses/currier-glass.webp':
            pick = np.flatnonzero(faces['texture'] == texid)
            u, v = faces['sample'][pick].T
            pane = (u > 0) & (u < 63)
            face = (u > 63)
            photo = swatches[name][v // 8, u // 8]
            surface_mat[pick[pane]] = palette_match(photo[pane], HOUSE_GLASS)
            surface_mat[pick[face]] = palette_match(photo[face], HOUSE_BRICK)
            surface_mat[pick[~(face | pane)]] = P['bronze frame']
            continue
        family = house_surface_family(name, house_key)
        if family is None:
            continue
        pick = np.flatnonzero(faces['texture'] == texid)
        if not len(pick):
            continue
        surface_mat[pick] = palette_match(rgb[pick], family)
        if house_key.startswith('mather'):
            categories = {ARCHITECTURAL_CONCRETE:'concrete', EXPOSED_AGGREGATE:'exposed aggregate',
                          HOUSE_BRICK:'brick', HOUSE_GLASS:'glass', HOUSE_JOINERY:'joinery'}
            usage = categories[family]
            mather_counts[usage] = mather_counts.get(usage, 0) + len(pick)
    pieces = [(geometry, surface_mat)]
    collision = geometry[(faces['flags'] & 1) != 0]
    panes = np.fromfile(str(faces_path) + '.panes', '<f4').reshape(-1,9)
    panes = np.unique(np.round(panes, 3), axis=0)
    cx, cy, cz, tx, ty, nx, ny, width, height = panes.T
    count = len(panes)

    def window_panel(l, r, b, t, d, mat):
        def pt(u,v):
            return np.column_stack((cx + tx*u + nx*d, cy + ty*u + ny*d, cz+v))
        a, bb, c, e = pt(l,b), pt(r,b), pt(r,t), pt(l,t)
        triangles = np.stack((a,bb,c,a,c,e),axis=1).reshape(-1,3,3)
        # Match Unreal's clockwise front face (the source tangent may point either way).
        flip = (np.cross(triangles[:,2]-triangles[:,0],triangles[:,1]-triangles[:,0])[:,:2] *
                np.repeat(np.column_stack((nx,ny)),2,axis=0)).sum(axis=1) < 0
        triangles[flip] = triangles[flip][:,[0,2,1]]
        mats = np.repeat(mat, 2) if isinstance(mat,np.ndarray) else np.full(2*count, P[mat],dtype='uint8')
        pieces.append((triangles.astype('float32'),mats))

    w, h = width/2, height/2
    shade = np.round(cx*3 + cy*7 + cz*17).astype('int32') % 17
    glass = np.where(shade<=1,P['lamplight'],np.where(shade<9,P['blue glass'],P['teal glass']))
    window_panel(-w,w,-h,h,.055,glass)
    window_panel(-w-.055,-w+.015,-h,h,.135,'limestone')
    window_panel(w-.015,w+.055,-h,h,.135,'limestone')
    window_panel(-w-.09,w+.09,-h-.06,-h+.08,.18,'limestone')
    window_panel(-w-.07,w+.07,h-.03,h+.065,.15,'limestone')
    window_panel(-w,w,-.035,.035,.10,'pale slate')

    polygons = []
    def polygons_for(ring, holes=()):
        poly = Polygon(ring,holes)
        if not poly.is_valid: poly=shapely.make_valid(poly)
        return [p for p in shapely.get_parts(poly) if p.geom_type=='Polygon' and p.area>.002]

    def surface(ring, holes, z, mat):
        for poly in polygons_for(ring,holes):
            tri = shapely.get_parts(shapely.constrained_delaunay_triangles(poly))
            if not len(tri): continue
            xy = shapely.get_coordinates(tri).reshape(-1,4,2)[:,:3]
            v = np.empty((len(xy),3,3),dtype='float32')
            v[:,:,:2]=xy; v[:,:,2]=z
            flip=np.cross(v[:,2]-v[:,0],v[:,1]-v[:,0])[:,2]<0
            v[flip]=v[flip][:,[0,2,1]]
            polygons.append((v,P[mat]))

    # Road and sidewalk polygons use the City's surveyed curb outlines. Centerlines
    # are only used for paint along named, wider streets, not duplicate roadbeds.
    for park in world['parks']: surface(park['ring'],park.get('holes',[]),.015,'green')
    for ring in world['water']: surface(ring,[],.03,'water')
    for lawn in lawns['lawns']: surface(lawn['ring'],lawn.get('holes',[]),.055,'turf')
    for item in world['surfaces']:
        kind, material = item['kind'], item['material']
        if kind in ('road','parking','bridge'): key,z='road',.08
        elif material=='brick': key,z='brick walk',.13
        elif material in ('soil','gravel'): key,z='earth path',.11
        elif material=='concrete' or kind=='sidewalk': key,z='concrete',.12
        else: key,z='aggregate',.10
        surface(item['ring'],item.get('holes',[]),z,key)
    for field in lawns['theatrePaths']: surface(field['ring'],field.get('holes',[]),.15,'aggregate')
    dashes=0
    for road in world['roads']:
        if road['kind']!='street' or road['width']<8.5 or not re.search(
                r'massachusetts|mount auburn|john f kennedy|memorial|cambridge st|broadway|garden st|quincy st|anderson bridge',
                road['name'],re.I): continue
        for a,b in zip(road['line'],road['line'][1:]):
            px,py=b[0]-a[0],b[1]-a[1]; length=math.hypot(px,py)
            if length<10: continue
            ux,uy=px/length,py/length
            for at in range(3,int(length)-5,10):
                corners=[[a[0]+ux*(at+t)-uy*v,a[1]+uy*(at+t)+ux*v] for t,v in [(0,-.08),(3,-.08),(3,.08),(0,.08)]]
                surface(corners,[],.15,'road paint'); dashes+=1
    for mat in sorted(set(mat for _,mat in polygons)):
        layer = np.concatenate([v for v,m in polygons if m==mat])
        pieces.append((layer, np.full(len(layer),mat,dtype='uint8')))

    trees=[]
    for pt,i in zip(world['trees'],world['treeData']):
        if i['id'] in ('H1545120','H1545121'): continue
        if i['id']=='H1543914': pt=[-258.3,-6.5]
        dia=i.get('diameter') or 0
        small=bool(re.search(r'cherry|dogwood|crab|redbud|pear|magnolia',i.get('species',''),re.I))
        conifer=bool(re.search(r'fir\b|pine|spruce|cypress|cedar|hemlock|juniper|larch',i.get('species',''),re.I))
        height=i.get('height') or max(2.15,min(37,3.8+.37*dia if small else 5.3+.48*dia))
        radius=i.get('radius') or max(.9,min(21,height*(.24 if conifer else .43)))
        trunk=dia*.0127 if dia else max(.045,min(.69,(height+radius*1.9)*.0095))
        seed=zlib.crc32(str(i['id']).encode())
        trees.append((round(pt[0]*100),round(pt[1]*100),round(height*100),round(radius*100),
                      max(2,round(trunk*100)),4 if conifer else seed%4,seed%256))

    # Use true triangle/pavement clearances for gameplay circles. A closed horizontal
    # roof 15m overhead must not accidentally fill a courtyard.
    obs=[]
    for b in world['buildings']: obs.extend(polygons_for(b['ring'],b.get('holes',[])))
    for road in world['roads']:
        if road['kind']=='street': obs.append(LineString(road['line']).buffer(road['width']/2))
    for ring in world['water']: obs.extend(polygons_for(ring))
    # Authored walls, gate piers and stairs augment the city footprints.
    for tri in collision[(collision[:,:,2].min(axis=1) < 4) & (collision[:,:,2].max(axis=1) > .22)]:
        obs.append(shapely.MultiPoint(tri[:,:2]).convex_hull)
    for x,y,_,_,trunk,_,_ in trees:
        obs.append(shapely.Point(x/100,y/100).buffer(trunk/100+.15))
    grid=shapely.STRtree(obs)
    venues=[]
    offsets=np.array([(x,y) for x in range(-24,25) for y in range(-24,25) if x*x+y*y<=24*24])
    for name,seed in VENUES:
        xy=np.round(np.array(seed)+offsets,2)
        nearest,dist=grid.query_nearest(shapely.points(xy),return_distance=True,all_matches=False)
        ordered=np.empty(len(xy)); ordered[nearest[0]]=dist
        i=np.argmax(np.minimum(ordered,14)-.09*np.linalg.norm(offsets,axis=1))
        x,y=np.rint(xy[i]*100).astype(int)
        clear=math.floor(100*ordered[i])
        radius=min(1200,50*((clear-100)//50))
        if radius < 650: raise ValueError(f'{name} has only {radius}cm')
        venues.append(dict(name=name,east_cm=int(x),south_cm=int(y),radius_cm=radius,clearance_cm=clear))

    # Broken chalk circles distinguish the sport's play area from the surveyed surroundings.
    # Stamp each dash directly above the measured surface at its midpoint.
    pitch_surface=[]
    for item in world['surfaces']:
        for poly in polygons_for(item['ring'],item.get('holes',[])):
            pitch_surface.append(poly)
    surface_grid=shapely.STRtree(pitch_surface)
    pitch=[]
    for venue in venues:
        x,y,r=venue['east_cm']/100,venue['south_cm']/100,venue['radius_cm']/100
        for j in range(48):
            a=j*math.tau/48; b=(j+.63)*math.tau/48
            mid=shapely.Point(x+r*math.cos((a+b)/2),y+r*math.sin((a+b)/2))
            z=.164 if len(surface_grid.query(mid,predicate='intersects')) else .069
            width=.13 if j%12==0 else .07
            pts=[[x+rr*math.cos(t),y+rr*math.sin(t),z] for rr,t in [(r-width,a),(r-width,b),(r+width,b),(r+width,a)]]
            pitch.extend([[pts[0],pts[1],pts[2]],[pts[0],pts[2],pts[3]]])
    chalk=np.array(pitch,dtype='float32')
    pieces.append((chalk,np.full(len(chalk),P['ivory'],dtype='uint8')))

    # Tile/section arrays are independently indexed. Welding includes a packed face
    # normal, preserving corners while joining coplanar triangles. The collision group
    # has no material and only contains substantial architecture.
    pieces.append((collision, np.full(len(collision),255,dtype='uint8')))
    v=np.concatenate([x[0] for x in pieces]); mat=np.concatenate([x[1] for x in pieces]).astype('int32')
    q=np.rint(v*100).astype('int32')
    n=np.cross(v[:,2]-v[:,0],v[:,1]-v[:,0])
    length=np.linalg.norm(n,axis=1)
    rounded_cross=np.cross((q[:,2]-q[:,0]).astype('int64'),(q[:,1]-q[:,0]).astype('int64'))
    keep=(np.abs(rounded_cross).sum(axis=1)>0)&(length>1e-8)
    # Retain authored lighting on large planes but repair tiny triangles whose winding
    # flips during centimetre quantization.
    flipped=(n*rounded_cross).sum(axis=1)<0
    n[flipped]=rounded_cross[flipped]
    length[flipped]=np.linalg.norm(n[flipped],axis=1)
    q,mat,n,length=q[keep],mat[keep],n[keep],length[keep]
    n=np.rint(127*n/length[:,None]).astype(np.int32)&255
    normals=n[:,0] | (n[:,1]<<8) | (n[:,2]<<16)
    normals[mat==255]=0
    tile=np.floor_divide(q[:,:,:2].sum(axis=1), 3*18000)
    key=((tile[:,0]+128)*256+tile[:,1]+128)*256+mat
    ids=np.argsort(key,kind='stable')
    groups=np.split(ids,np.flatnonzero(np.diff(key[ids]))+1)
    if native_surface_writer is not None:
        native_surface_writer(faces, info, keep, groups, tile, mat)
    chunks={}
    for ids in groups:
        loc=tuple(int(i) for i in tile[ids[0]])
        coords=np.empty((len(ids),3,4),dtype='<i4'); coords[:,:,:3]=q[ids]; coords[:,:,3]=normals[ids,None]
        entries=coords.reshape(-1,4).view('V16').ravel()
        unique,indices=np.unique(entries,return_inverse=True)
        record=struct.pack('<III',int(mat[ids[0]]),len(unique),len(indices))+unique.tobytes()+indices.astype('<u4').tobytes()
        chunks.setdefault(loc,[]).append(record)
    raw=bytearray(struct.pack('<4I',len(palette),len(chunks),len(trees),len(world['buildings'])))
    for r,g,b in palette:raw.extend((r,g,b,255))
    for (x,y),records in chunks.items():
        raw.extend(struct.pack('<iiI',x,y,len(records)));raw.extend(b''.join(records))
    for tree in trees:raw.extend(struct.pack('<iiHHHBB',*tree))
    payload=b'BWM1'+struct.pack('<I',len(raw))+zlib.compress(raw,9)
    DATA.mkdir(parents=True,exist_ok=True)
    (DATA/'Survey.bwm').write_bytes(payload)
    report=dict(source_revision=subprocess.check_output(['git','-C',str(source),'rev-parse','HEAD'],text=True).strip(),
                source_footprints=len(world['buildings']),source_3d_mesh_records=len(world['meshes']),
                source_3d_triangles=(source/'assets/structures.bin').stat().st_size//36,
                source_surfaces=len(world['surfaces']),source_road_and_path_centerlines=len(world['roads']),
                road_markings=dashes,pitch_markings=len(pitch)//2,municipal_parks=len(world['parks']),osm_lawns=len(lawns['lawns']),
                source_texture_swatches=len(texture_files),architecture_layers=info['totals'],
                mather_material_triangles=mather_counts,
                source_registered_window_positions=count,trees=len(trees),tiles=len(chunks),
                visible_triangles=int((mat!=255).sum()),collision_triangles=int((mat==255).sum()),
                bytes=len(payload),sha256=hashlib.sha256(payload).hexdigest(),venues=venues)
    (DATA/'Survey.json').write_text(json.dumps(report,indent=2)+'\n')
    HEADER.write_text(native_venues(venues))
    verify()


if __name__ == '__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source',nargs='?',type=Path,help='pinned Harvard simulator checkout')
    parser.add_argument('--verify',action='store_true')
    parser.add_argument('--faces',type=Path,help='reuse a local intermediate extract to iterate on geometry')
    args=parser.parse_args()
    if args.verify: verify()
    else:
        if not args.source: parser.error('supply a source checkout or --verify')
        with tempfile.TemporaryDirectory() as temp:
            faces=args.faces or Path(temp)/'faces'
            if not args.faces:
                subprocess.run([shutil.which('node') or 'node','--max-old-space-size=7000',str(ROOT/'Tools'/'extract_facades.mjs'),
                                str(args.source.resolve()),str(faces)],check=True)
            bake(args.source.resolve(),faces)

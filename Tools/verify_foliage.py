"""Check the FBX geometry, alpha masks and tree identities from the shipped files.

blender -b -t 2 -P Tools/verify_foliage.py [-- /tmp/optional-study.webp]
"""
from collections import Counter
import math
from pathlib import Path
import struct
import sys
from tempfile import TemporaryDirectory
import zlib

import bpy
from mathutils import Vector
from PIL import Image, ImageDraw, ImageFont

ROOT=Path(__file__).resolve().parents[1]
FOLDER=ROOT/'Art/CampusSurfaces/Foliage'
NAMES=('Elm','Compound','Oak','Round','Plane','Small','Conifer','GardenBeech')


def read_trees():
    campus=ROOT/'Content/Campus'
    inventory=(campus/'FoliageInventory.bwg').read_bytes()
    raw=zlib.decompress((campus/'Survey.bwm').read_bytes()[8:])
    _,_,count,_=struct.unpack_from('<4I',raw)
    magic,registered=struct.unpack_from('<4sI',inventory);assert magic==b'BWG1' and registered==count
    base_radius=struct.unpack_from('<8f',inventory,8);assert all(.005<r<.15 for r in base_radius)
    rows=list(struct.iter_unpack('<iiHHHBB',raw[-16*count:]));forms=list(struct.iter_unpack('<iihB',inventory[40:]))
    assert len(rows)==len(forms)==count and all(abs(x-c[0])<=1 and abs(y-c[1])<=1 and k<8 for (x,y,_,k),c in zip(forms,rows))
    assert sum(k==7 for _,_,_,k in forms)==1 and sum(z<0 for _,_,z,_ in forms)==1
    print('Coordinate-matched survey roots:',count,'; forms:',dict(Counter(NAMES[r[-1]] for r in forms)),flush=True)
    return rows,forms,base_radius


def load_tree(name,lod):
    path=FOLDER/'Meshes'/f'SM_Campus{name}_LOD{lod}.fbx'
    bpy.ops.import_scene.fbx(filepath=str(path),use_custom_normals=True)
    obj=bpy.context.selected_objects[0];assert obj.type=='MESH';return obj


def check_geometry():
    for name in NAMES:
        counts=[]
        for lod in range(3):
            obj=load_tree(name,lod);mesh=obj.data
            assert len(mesh.uv_layers)==2 and mesh.color_attributes and mesh.has_custom_normals
            assert all(len(p.vertices)==3 for p in mesh.polygons)
            counts.append(len(mesh.polygons)); corners=[obj.matrix_world@v.co for v in mesh.vertices]
            if lod==0:
                assert abs(max(v.z for v in corners)-1)<.001 and abs(max(math.hypot(v.x,v.y) for v in corners)-1)<.001
                assert max(u.uv.x for u in mesh.uv_layers[1].data)>1 and min(u.uv.x for u in mesh.uv_layers[1].data)==0
            else: assert len(set(p.material_index for p in mesh.polygons))==(2 if lod==1 else 1)
            bpy.data.objects.remove(obj,do_unlink=True)
        assert 1700<=counts[0]<2600 and counts[1] < .6*counts[0] and counts[2]==8
        print(name,counts,flush=True)
    for name in ['T_CampusBoughs','T_CampusCrownDistance']:
        a=Image.open(FOLDER/(name+'.png')).getchannel('A');assert a.getextrema()==(0,255)
        assert all(d & (d-1)==0 for d in a.size)
        assert sum(a.histogram()[103:])>.05*a.width*a.height


def material(name,color,image=None):
    m=bpy.data.materials.new(name);m.use_nodes=True
    t=m.node_tree;shader=t.nodes.get('Principled BSDF');shader.inputs['Base Color'].default_value=(*color,1)
    shader.inputs['Roughness'].default_value=.86
    if image:
        tex=t.nodes.new('ShaderNodeTexImage');tex.image=bpy.data.images.load(str(FOLDER/(image+'.png')),check_existing=True)
        attr=t.nodes.new('ShaderNodeVertexColor');attr.layer_name='CanopyShade'
        mix=t.nodes.new('ShaderNodeMixRGB');mix.blend_type='MULTIPLY';mix.inputs[0].default_value=1
        t.links.new(tex.outputs['Color'],mix.inputs[1]);t.links.new(attr.outputs['Color'],mix.inputs[2]);t.links.new(mix.outputs[0],shader.inputs['Base Color'])
        if image=='T_CampusBoughs':
            # The native two-sided foliage material transmits light through its
            # subsurface color. Model the same response on these thin leaves.
            translucent=t.nodes.new('ShaderNodeBsdfTranslucent');t.links.new(mix.outputs[0],translucent.inputs['Color'])
            leaf=t.nodes.new('ShaderNodeMixShader');leaf.inputs[0].default_value=.32
            t.links.new(shader.outputs[0],leaf.inputs[1]);t.links.new(translucent.outputs[0],leaf.inputs[2])
            mask=t.nodes.new('ShaderNodeMath');mask.operation='GREATER_THAN';mask.inputs[1].default_value=.4
            t.links.new(tex.outputs['Alpha'],mask.inputs[0]);cutout=t.nodes.new('ShaderNodeMixShader');clear=t.nodes.new('ShaderNodeBsdfTransparent')
            t.links.new(mask.outputs[0],cutout.inputs[0]);t.links.new(clear.outputs[0],cutout.inputs[1]);t.links.new(leaf.outputs[0],cutout.inputs[2])
            t.links.new(cutout.outputs[0],t.nodes.get('Material Output').inputs['Surface'])
    return m


def comparison(output,trees,identities,stem_radii):
    # Same three inventory sizes, rotation, camera, sun and ground on both sides.
    # Positions are spaced apart for this asset inspection, and do not depict a real grove.
    scene=bpy.context.scene;scene.render.engine='CYCLES';scene.cycles.samples=24;scene.cycles.use_denoising=False
    scene.cycles.transparent_max_bounces=12;scene.render.resolution_x=890;scene.render.resolution_y=580;scene.render.resolution_percentage=100
    scene.world=bpy.data.worlds.new('Daylight');scene.world.use_nodes=True
    bg=scene.world.node_tree.nodes.get('Background');bg.inputs[0].default_value=(.67,.80,.92,1);bg.inputs[1].default_value=.75
    bpy.ops.object.camera_add(location=(0,-52,10));cam=bpy.context.object;cam.rotation_euler=(Vector((0,0,6.8))-cam.location).to_track_quat('-Z','Y').to_euler();cam.data.type='ORTHO';cam.data.ortho_scale=36.3;scene.camera=cam
    bpy.ops.object.light_add(type='SUN',location=(0,0,15));sun=bpy.context.object;sun.rotation_euler=(.56,-.67,-.3);sun.data.energy=2.6;sun.data.angle=.055
    bpy.ops.mesh.primitive_plane_add(size=430);bpy.context.object.data.materials.append(material('Grass',(.23,.30,.16)))
    bark=material('Photographic bark',(1,1,1),'T_CampusBark');leaf=material('Photographic leaves',(1,1,1),'T_CampusBoughs')
    old_tree=material('Old brown',(.13,.075,.042));old_broad=material('Old broad leaves',(.13,.22,.115));old_pine=material('Old pine',(.067,.142,.10))
    selected=[]
    for kind,x in [(0,-10.6),(7,.05),(6,10.6)]:
        i=min((i for i,row in enumerate(identities) if row[3]==kind),key=lambda i:abs(trees[i][2]-1500)+abs(trees[i][3]-520))
        _,_,h,r,t,_,seed=trees[i];selected.append((kind,x,h/100,r/100,t/100,seed))
    def old(kind,x,h,r,trunk,seed):
        def shape(where,size,mat,style,yaw=0):
            if style=='stem':bpy.ops.mesh.primitive_cylinder_add(vertices=24,radius=.5,depth=1,location=where)
            elif style=='pine':bpy.ops.mesh.primitive_cone_add(vertices=32,radius1=.5,depth=1,location=where)
            else:bpy.ops.mesh.primitive_uv_sphere_add(segments=24,ring_count=12,radius=.5,location=where)
            o=bpy.context.object;o.scale=size;o.rotation_euler.z=math.radians(yaw);o.data.materials.append(mat)
            for f in o.data.polygons:f.use_smooth=True
            return o
        out=[shape((x,0,h*.275),(2*trunk,2*trunk,h*.55),old_tree,'stem')]
        if kind==6:
            out.extend([shape((x,0,h*.48),(2*r,2*r,h*.65),old_pine,'pine'),shape((x,0,h*.72),(1.45*r,1.45*r,h*.56),old_pine,'pine')])
        else:
            out.append(shape((x,0,h*.72),(1.62*r,1.63*r,h*.56),old_broad,'broad',seed))
            for j in range(2):
                angle=seed*2*math.pi/256+j*2.68
                out.append(shape((x+r*.40*math.cos(angle),r*.4*math.sin(angle),h*.57),(1.37*r,1.18*r,h*.43),old_broad,'broad',seed+j*53))
        return out
    with TemporaryDirectory() as temp:
        for version in ('before','after'):
            placed=[]
            for kind,x,h,r,trunk,seed in selected:
                if version=='before':placed.extend(old(kind,x,h,r,trunk,seed));continue
                o=load_tree(NAMES[kind],0);placed.append(o)
                assert o.data.materials[0].name.startswith('Bark') and o.data.materials[1].name.startswith('Boughs')
                o.data.materials[0]=bark;o.data.materials[1]=leaf;o.location=(x,0,0);o.scale=(r,r,h);o.rotation_euler.z=seed*math.tau/256
                # Apply the same vertex-normal displacement used by the native bark material.
                diff=trunk-r*stem_radii[kind];mesh=o.data;data=mesh.uv_layers[1].data
                offsets={loop.vertex_index:data[loop.index].uv.x for loop in mesh.loops}
                for vi,fraction in offsets.items():
                    if fraction:
                        v=mesh.vertices[vi];n=Vector((v.normal.x/r,v.normal.y/r,v.normal.z/h)).normalized()*diff*fraction
                        v.co+=Vector((n.x/r,n.y/r,n.z/h))
            scene.render.filepath=str(Path(temp)/(version+'.png'));bpy.ops.render.render(write_still=True)
            for obj in placed:bpy.data.objects.remove(obj,do_unlink=True)
        images=[Image.open(Path(temp)/(v+'.png')).convert('RGB') for v in ['before','after']]
        out=Image.new('RGB',(1540,581),'#f4f3ec');draw=ImageDraw.Draw(out)
        def ft(n,style='Sans'):
            try:return ImageFont.truetype(f'DejaVu{style}.ttf',n)
            except OSError:return ImageFont.load_default(size=n)
        draw.text((22,15),'Harvard’s urban tree canopy',font=ft(30,'Serif'),fill='#292b28')
        draw.text((22,59),'Original native shapes',font=ft(17,'Sans-Bold'),fill='#454942');draw.text((781,59),'Rebuilt native tree meshes',font=ft(17,'Sans-Bold'),fill='#762b36')
        for i,im in enumerate(images):out.paste(im.resize((737,460),Image.Resampling.LANCZOS),(22+759*i,89))
        draw.text((22,555),'Blender mesh study  ·  Elm, Kirkland garden beech and conifer at their surveyed sizes  ·  Identical camera and lighting',font=ft(15),fill='#51554b')
        out.save(output,'WEBP',method=6,quality=88)


bpy.ops.wm.read_factory_settings(use_empty=True)
trees,ids,radii=read_trees();check_geometry()
if '--' in sys.argv:
    comparison(Path(sys.argv[sys.argv.index('--')+1]),trees,ids,radii)

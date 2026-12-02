"""Export the native, three-LOD campus trees in Blender.

blender -b -P Tools/author_foliage.py -- /tmp/foliage.json
The input comes from extract_foliage.mjs. Geometry units here are metres.
"""
import json
import math
from pathlib import Path
import sys

import bpy
from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
FOLDER = ROOT / 'Art/CampusSurfaces/Foliage'
project = json.loads(Path(sys.argv[sys.argv.index('--') + 1]).read_text())
FORMS = project['forms']
for source, target in [('canopy-bark','T_CampusBark'), ('canopy-boughs','T_CampusBoughs'), ('canopy-distance','T_CampusCrownDistance')]:
    with Image.open(Path(project['source'])/'assets/environment'/(source+'.webp')) as image:
        # Unreal's desktop cook can mip a power-of-two atlas at each distance.
        # The authored UVs address normalized cells and survive the resampling.
        size=tuple(1 << (d-1).bit_length() for d in image.size)
        image.resize(size,Image.Resampling.LANCZOS).save(FOLDER/(target+'.png'),optimize=True)


def mesh_object(name, sections):
    positions, faces, slots, uv, tint, normal, width = [], [], [], [], [], [], []
    for slot, data in enumerate(sections):
        vertex_count = len(data['position']) // 3
        first = len(positions)
        for i in range(vertex_count):
            x,y,z = data['position'][3*i:3*i+3]
            nx,ny,nz = data['normal'][3*i:3*i+3]
            positions.append((x,-z,y)); normal.append((nx,-nz,ny))
            tint.append(tuple(min(1,c) for c in data['color'][3*i:3*i+3]) + (1,))
            uv.append(data['uv'][2*i:2*i+2]); width.append(data['width'][i])
        indices = data['indices']
        faces.extend(tuple(first+j for j in indices[i:i+3]) for i in range(0,len(indices),3))
        slots.extend([slot] * (len(indices)//3))
    mesh = bpy.data.meshes.new(name); mesh.from_pydata(positions,[],faces); mesh.update()
    obj = bpy.data.objects.new(name,mesh); bpy.context.collection.objects.link(obj)
    for data in sections: mesh.materials.append(bpy.data.materials[data['slot']]);
    tex = mesh.uv_layers.new(name='Photograph'); radius = mesh.uv_layers.new(name='BarkWidth')
    mesh.uv_layers.active_index=0
    colors = mesh.color_attributes.new(name='CanopyShade',type='FLOAT_COLOR',domain='POINT')
    colors.data.foreach_set('color',[c for rgba in tint for c in rgba]); mesh.color_attributes.active_color=colors
    mesh.polygons.foreach_set('material_index',slots); mesh.polygons.foreach_set('use_smooth',[True]*len(faces))
    for loop in mesh.loops:
        i=loop.vertex_index;tex.data[loop.index].uv=uv[i];radius.data[loop.index].uv=(width[i],0)
    mesh.normals_split_custom_set_from_vertices(normal)
    return obj


def far_section(profile):
    # Three fixed billboard planes and an overhead cutout. Top and side pictures
    # are pre-rendered from the same urban tree profiles as the close mesh.
    data={'slot':'CrownDistance','position':[],'normal':[],'color':[],'uv':[],'width':[],'indices':[]}
    column=profile if profile<7 else 3
    def card(corners,normal,row):
        start=len(data['position'])//3
        for xyz,(u,v) in zip(corners,[(0,0),(1,0),(1,1),(0,1)]):
            data['position'].extend(xyz);data['normal'].extend(normal);data['color'].extend((.9,.94,.82));data['width'].append(0)
            data['uv'].extend(((column+.005+.99*u)/7,(row+.005+.99*v)/4))
        data['indices'].extend(start+i for i in (0,1,2,0,2,3))
    for i in range(3):
        a=i*math.pi/3.;x=1.21*math.cos(a);z=1.21*math.sin(a)
        card([(-x,-.105,-z),(x,-.105,z),(x,1.105,z),(-x,1.105,-z)],(-math.sin(a),0,math.cos(a)),0)
    card([(-1.21,.68,1.21),(1.21,.68,1.21),(1.21,.68,-1.21),(-1.21,.68,-1.21)],(0,1,0),2)
    return data


def levels(form,profile):
    stem=form['stemRadius']; wood=form['wood']; leaves=form['leaves']
    wood['slot']='Bark';wood['width']=[]
    for i in range(0,len(wood['position']),3):
        p=wood['position'][i:i+3];a=wood['stemAxis'][i:i+3]
        # Native bark WPO applies this radial fraction times the difference
        # between the nominal trunk radius and the inventory diameter / 2.
        wood['width'].append(math.sqrt(sum((x-y)**2 for x,y in zip(p,a)))/stem)
    leaves['slot']='Boughs';leaves['width']=[0]*(len(leaves['position'])//3)
    mid={k:[] for k in ('position','normal','color','width','uv','indices')};mid['slot']='Boughs'
    for start in range(0,len(leaves['width']),10):  # one of each two authored sprays
        first=len(mid['width'])
        for key,stride in [('position',3),('normal',3),('color',3),('uv',2),('width',1)]:
            mid[key].extend(leaves[key][start*stride:(start+4)*stride])
        mid['indices'].extend(first+i for i in (0,1,2,0,2,3))
    return ([wood,leaves],[wood,mid],[far_section(profile)])


bpy.ops.wm.read_factory_settings(use_empty=True)
for name in ['Bark','Boughs','CrownDistance']:bpy.data.materials.new(name)
for i,form in enumerate(FORMS):
    for lod,sections in enumerate(levels(form,i)):
        name='SM_Campus'+form['name'];obj=mesh_object(name,sections)
        bpy.context.view_layer.objects.active=obj;obj.select_set(True)
        path=FOLDER/'Meshes'/(f'{name}_LOD{lod}.fbx')
        bpy.ops.export_scene.fbx(filepath=str(path),use_selection=True,object_types={'MESH'},axis_forward='-Y',axis_up='Z',
            global_scale=1,apply_unit_scale=True,apply_scale_options='FBX_SCALE_UNITS',bake_anim=False,
            use_mesh_modifiers=False,use_triangles=True,mesh_smooth_type='FACE',colors_type='LINEAR',use_custom_props=False)
        print(path.name,'triangles',len(obj.data.polygons),flush=True)
        mesh=obj.data;bpy.data.objects.remove(obj,do_unlink=True);bpy.data.meshes.remove(mesh)

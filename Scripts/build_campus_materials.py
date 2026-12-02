"""Run in Unreal Editor 5.5 or via -run=pythonscript to build cookable campus assets."""
import hashlib
from pathlib import Path
import sys
import unreal as ue

ROOT=Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir())).resolve()
ART=ROOT/'Art/CampusSurfaces'
PACKAGE='/Game/CampusMaterials'
sys.path.insert(0,str(ROOT/'Scripts'))
lib=ue.EditorAssetLibrary
graph=ue.MaterialEditingLibrary


def asset_path(p):
    return PACKAGE+'/'+p.relative_to(ART).with_suffix('').as_posix()


def import_texture(path):
    dest=asset_path(path)
    task=ue.AssetImportTask()
    for key,value in dict(filename=str(path),destination_path=dest.rsplit('/',1)[0],destination_name=path.stem,
                          automated=True,replace_existing=True,save=True).items():
        task.set_editor_property(key,value)
    ue.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    tex=lib.load_asset(dest)
    if not tex: raise RuntimeError('Unreal failed to import '+str(path))
    normal=path.stem.endswith('_Normal'); packed=path.stem.endswith('_RMA')
    if normal or packed:
        tex.set_editor_property('srgb',False)
        tex.set_editor_property('compression_settings',ue.TextureCompressionSettings.TC_NORMALMAP if normal else ue.TextureCompressionSettings.TC_MASKS)
    # Leave repeating source UVs intact. UE builds platform mips and block compression at cook.
    lib.save_loaded_asset(tex,False)


def master(foliage):
    name='M_SurveyFoliage' if foliage else 'M_SurveySurface'
    mat=lib.load_asset(PACKAGE+'/'+name) if lib.does_asset_exist(PACKAGE+'/'+name) else None
    if not mat:
        mat=ue.AssetToolsHelpers.get_asset_tools().create_asset(name,PACKAGE,ue.Material,ue.MaterialFactoryNew())
    if not mat: raise RuntimeError('Unable to create '+name)
    graph.delete_all_material_expressions(mat)
    mat.set_editor_property('two_sided',foliage)
    mat.set_editor_property('used_with_instanced_static_meshes',True)
    if foliage:
        mat.set_editor_property('blend_mode',ue.BlendMode.BLEND_MASKED)
        mat.set_editor_property('opacity_mask_clip_value',.4)
        mat.set_editor_property('shading_model',ue.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
    P=ue.MaterialProperty
    def node(kind,x,y):
        obj=graph.create_material_expression(mat,kind,x,y)
        if not obj: raise RuntimeError('Unable to create '+str(kind))
        return obj
    def wire(a,port,b,inp):
        if graph.connect_material_expressions(a,port,b,inp): return
        # Unary expression pins can be unnamed on different 5.x editor releases.
        if inp=='Input' and graph.connect_material_expressions(a,port,b,''): return
        raise RuntimeError('Material connection '+inp)
    def output(a,port,prop):
        if not graph.connect_material_property(a,port,prop): raise RuntimeError('Material output '+str(prop))
    coordinates=node(ue.MaterialExpressionTextureCoordinate,-1760,-130)
    scale=node(ue.MaterialExpressionVectorParameter,-1760,40)
    scale.set_editor_property('parameter_name','UVScale')
    scale.set_editor_property('default_value',ue.LinearColor(1,1,0,0))
    xy=node(ue.MaterialExpressionComponentMask,-1560,50)
    for k in ('r','g','b','a'): xy.set_editor_property(k,k in ('r','g'))
    wire(scale,'',xy,'Input')
    uv=node(ue.MaterialExpressionMultiply,-1320,-110)
    wire(coordinates,'',uv,'A');wire(xy,'',uv,'B')
    def sampler(name,suffix,sampler_type,y):
        obj=node(ue.MaterialExpressionTextureSampleParameter2D,-960,y)
        texture=lib.load_asset(PACKAGE+'/Maps/T_Neutral_'+suffix)
        obj.set_editor_property('parameter_name',name)
        obj.set_editor_property('texture',texture)
        obj.set_editor_property('sampler_type',sampler_type)
        wire(uv,'',obj,'UVs')
        return obj
    def scalar(name,val,y):
        obj=node(ue.MaterialExpressionScalarParameter,-680,y)
        obj.set_editor_property('parameter_name',name);obj.set_editor_property('default_value',val)
        return obj
    def multiply(a,pa,b,pb,x,y):
        obj=node(ue.MaterialExpressionMultiply,x,y)
        wire(a,pa,obj,'A');wire(b,pb,obj,'B');return obj
    base=sampler('BaseMap','Base',ue.MaterialSamplerType.SAMPLERTYPE_COLOR,-300)
    vertex=node(ue.MaterialExpressionVertexColor,-960,-500)
    tint=node(ue.MaterialExpressionVectorParameter,-680,-590);tint.set_editor_property('parameter_name','Tint')
    tint.set_editor_property('default_value',ue.LinearColor(1,1,1,1))
    dyed=multiply(base,'RGB',vertex,'',-650,-310)
    colour=multiply(dyed,'',tint,'',-360,-340)
    output(colour,'',P.MP_BASE_COLOR)
    normal=sampler('NormalMap','Normal',ue.MaterialSamplerType.SAMPLERTYPE_NORMAL,60)
    if foliage:
        # Crown cards carry outward radial normals on both faces.
        sign=node(ue.MaterialExpressionTwoSidedSign,-685,90)
        output(multiply(normal,'RGB',sign,'',-360,50),'',P.MP_NORMAL)
    else:
        output(normal,'RGB',P.MP_NORMAL)
    rma=sampler('RMA','RMA',ue.MaterialSamplerType.SAMPLERTYPE_MASKS,300)
    rough=multiply(rma,'R',scalar('Roughness',.83 if foliage else 1,500),'',-360,230)
    if foliage:
        output(rough,'',P.MP_ROUGHNESS)
    else:
        # Registered windows and adjacent brick can be different triangles in one image.
        finish=node(ue.MaterialExpressionLinearInterpolate,-145,230)
        wire(rough,'',finish,'A'); wire(vertex,'A',finish,'B')
        wire(scalar('UseVertexRoughness',0,550),'',finish,'Alpha')
        output(finish,'',P.MP_ROUGHNESS)
    # With neutral RMA, the scalar alone controls bare bronze and opaque glazing.
    metal=node(ue.MaterialExpressionMax,-360,410);wire(rma,'G',metal,'A');wire(scalar('Metallic',0,650),'',metal,'B')
    output(metal,'',P.MP_METALLIC);output(rma,'B',P.MP_AMBIENT_OCCLUSION)
    output(scalar('Specular',.36 if foliage else .45,740),'',P.MP_SPECULAR)
    if foliage:
        output(base,'A',P.MP_OPACITY_MASK);output(colour,'',P.MP_SUBSURFACE_COLOR)
    graph.recompile_material(mat);lib.save_loaded_asset(mat,False)


def ensure_assets():
    import build_campus_foliage as foliage
    images=sorted(ART.rglob('*.png'))
    inputs=[p for p in ART.rglob('*') if p.is_file()]+[Path(__file__).resolve(),Path(foliage.__file__).resolve()]
    digest=hashlib.sha256()
    for p in sorted(inputs):
        digest.update(p.relative_to(ROOT).as_posix().encode());digest.update(p.read_bytes())
    version=digest.hexdigest()
    marker=ROOT/'Saved/CampusMaterials.json'
    expected=[asset_path(p) for p in images]+[PACKAGE+'/M_SurveySurface',PACKAGE+'/M_SurveyFoliage']+list(foliage.FOLIAGE_MESHES)
    expected += [PACKAGE+'/Foliage/'+name for name in ('M_CampusBark','MI_CampusBoughs','MI_CampusCrownDistance')]
    if marker.is_file() and marker.read_text()==version and all(lib.does_asset_exist(k) for k in expected):
        return
    for p in images: import_texture(p)
    master(False);master(True)
    foliage.build_foliage_meshes()
    missing=[k for k in expected if not lib.does_asset_exist(k)]
    if missing: raise RuntimeError('Required cook assets missing: '+str(missing))
    marker.parent.mkdir(parents=True,exist_ok=True);marker.write_text(version)
    ue.log('Prepared native campus materials and foliage for cooking.')

if __name__=='__main__': ensure_assets()

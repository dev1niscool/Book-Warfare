"""Unreal Editor 5.5 build step for the surveyed tree meshes and materials."""
from pathlib import Path
import unreal as ue

ROOT=Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
ART=ROOT/'Art/CampusSurfaces/Foliage/Meshes'
PACKAGE='/Game/CampusMaterials/Foliage'
NAMES=('Elm','Compound','Oak','Round','Plane','Small','Conifer','GardenBeech')
FOLIAGE_MESHES=[PACKAGE+'/SM_Campus'+n for n in NAMES]
ASSETS=ue.EditorAssetLibrary
GRAPH=ue.MaterialEditingLibrary


def asset(name,kind,factory):
    path=PACKAGE+'/'+name
    existing=ASSETS.load_asset(path) if ASSETS.does_asset_exist(path) else None
    value=existing or ue.AssetToolsHelpers.get_asset_tools().create_asset(name,PACKAGE,kind,factory)
    if not value: raise RuntimeError('Could not create '+path)
    return value


def bark_material():
    mat=asset('M_CampusBark',ue.Material,ue.MaterialFactoryNew())
    mat.set_editor_property('used_with_instanced_static_meshes',True)
    GRAPH.delete_all_material_expressions(mat)
    def node(kind,x,y):return GRAPH.create_material_expression(mat,kind,x,y)
    def link(a,output,b,input_name):
        if not GRAPH.connect_material_expressions(a,output,b,input_name):
            raise RuntimeError('Could not connect bark material '+input_name)
    def prop(a,output,p):
        if not GRAPH.connect_material_property(a,output,p):raise RuntimeError('Could not connect bark material '+str(p))
    def multiply(a,pa,b,pb,x,y):
        n=node(ue.MaterialExpressionMultiply,x,y);link(a,pa,n,'A');link(b,pb,n,'B');return n
    texture=node(ue.MaterialExpressionTextureSample,-850,-300)
    texture.set_editor_property('texture',ASSETS.load_asset(PACKAGE+'/T_CampusBark'))
    vertex=node(ue.MaterialExpressionVertexColor,-850,-100)
    prop(multiply(texture,'RGB',vertex,'',-470,-250),'',ue.MaterialProperty.MP_BASE_COLOR)
    rough=node(ue.MaterialExpressionConstant,-470,-50);rough.set_editor_property('r',.92)
    prop(rough,'',ue.MaterialProperty.MP_ROUGHNESS)
    # The encoded radial fraction runs from 1 at breast height to 0 at twig tips.
    # Per-instance custom data carries the measured minus authored stem radius (cm).
    texcoord=node(ue.MaterialExpressionTextureCoordinate,-900,220);texcoord.set_editor_property('coordinate_index',1)
    width=node(ue.MaterialExpressionComponentMask,-650,220)
    for channel in ('r','g','b','a'): width.set_editor_property(channel,channel=='r')
    link(texcoord,'',width,'')
    diff=node(ue.MaterialExpressionPerInstanceCustomData,-650,420);diff.set_editor_property('data_index',0)
    offset=multiply(width,'',diff,'',-430,280)
    normal=node(ue.MaterialExpressionVertexNormalWS,-430,480)
    displacement=multiply(normal,'',offset,'',-190,300)
    if not ue.BWCampus.connect_bark_world_offset(displacement):
        raise RuntimeError('Could not connect the measured trunk radius to World Position Offset')
    GRAPH.recompile_material(mat);ASSETS.save_loaded_asset(mat,False)
    return mat


def leaf_material(name,texture):
    mat=asset(name,ue.MaterialInstanceConstant,ue.MaterialInstanceConstantFactoryNew())
    GRAPH.set_material_instance_parent(mat,ASSETS.load_asset('/Game/CampusMaterials/M_SurveyFoliage'))
    GRAPH.set_material_instance_texture_parameter_value(mat,'BaseMap',ASSETS.load_asset(PACKAGE+'/'+texture))
    GRAPH.update_material_instance(mat);ASSETS.save_loaded_asset(mat,False)
    return mat


def import_tree(name,materials,editor):
    label='SM_Campus'+name
    ui=ue.FbxImportUI();ui.automated_import_should_detect_type=False
    ui.set_editor_property('mesh_type_to_import',ue.FBXImportType.FBXIT_STATIC_MESH)
    ui.import_mesh=True;ui.import_as_skeletal=False;ui.import_materials=False;ui.import_textures=False
    ui.auto_compute_lod_distances=False
    data=ui.static_mesh_import_data;data.set_editor_property('auto_generate_collision',False)
    data.set_editor_property('generate_lightmap_u_vs',False);data.set_editor_property('combine_meshes',True)
    data.set_editor_property('build_nanite',False)
    data.set_editor_property('normal_import_method',ue.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    data.set_editor_property('vertex_color_import_option',ue.VertexColorImportOption.REPLACE)
    task=ue.AssetImportTask();task.options=ui;task.factory=ue.FbxFactory()
    task.filename=str(ART/(label+'_LOD0.fbx'));task.destination_path=PACKAGE;task.destination_name=label
    task.automated=True;task.replace_existing=True;task.replace_existing_settings=True;task.save=True
    ue.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    mesh=ASSETS.load_asset(PACKAGE+'/'+label)
    if not mesh: raise RuntimeError('Missing imported '+label)
    for level in (1,2):
        if editor.import_lod(mesh,level,str(ART/(label+f'_LOD{level}.fbx')))!=level:
            raise RuntimeError(f'{label} LOD {level} import failed')
    slots=[]
    for slot,material in zip(('Bark','Boughs','CrownDistance'),materials):
        entry=ue.StaticMaterial();entry.set_editor_property('material_slot_name',slot)
        entry.set_editor_property('material_interface',material);slots.append(entry)
    mesh.set_editor_property('static_materials',slots)
    for level,slot_indices in enumerate(((0,1),(0,1),(2,))):
        for section,slot in enumerate(slot_indices):
            editor.set_lod_material_slot(mesh,slot,level,section)
            if editor.get_lod_material_slot(mesh,level,section)!=slot:
                raise RuntimeError(f'{label} LOD {level} material did not bind to section {section}')
    if not editor.set_lod_screen_sizes(mesh,[1.,.17,.063]) or editor.get_lod_count(mesh)!=3:
        raise RuntimeError('Missing authored native LODs on '+label)
    ASSETS.save_loaded_asset(mesh,False)


def build_foliage_meshes():
    editor=ue.get_editor_subsystem(ue.StaticMeshEditorSubsystem)
    if editor is None:
        raise RuntimeError('Foliage LOD import requires the full editor. Run -ExecutePythonScript=prepare_campus_assets.py.')
    # Maintain leaf coverage as the cook builds smaller mips for street-distance views.
    for atlas in ('T_CampusBoughs','T_CampusCrownDistance'):
        texture=ASSETS.load_asset(PACKAGE+'/'+atlas)
        texture.set_editor_property('do_scale_mips_for_alpha_coverage',True)
        texture.set_editor_property('alpha_coverage_thresholds',ue.Vector4(0,0,0,.4))
        ASSETS.save_loaded_asset(texture,False)
    mats=(bark_material(),leaf_material('MI_CampusBoughs','T_CampusBoughs'),
          leaf_material('MI_CampusCrownDistance','T_CampusCrownDistance'))
    # 5.5 defaults to Interchange. The legacy FBX API explicitly imports the two
    # authored LOD files and honors their custom normals and vertex colors.
    name='Interchange.FeatureFlags.Import.FBX'
    previous=ue.SystemLibrary.get_console_variable_int_value(name)
    ue.SystemLibrary.execute_console_command(None,name+' 0')
    try:
        for tree in NAMES: import_tree(tree,mats,editor)
    finally:
        ue.SystemLibrary.execute_console_command(None,name+' '+str(previous))

import unreal
S=r"C:/Users/Droga/AppData/Local/Temp/claude/ffd05a74ef3b2bd0/b6d5e220-9a79-46fb-aeee-fecc40ad74be/scratchpad/ruin/"
D='/Game/Arena/FX/Tumor'; eal=unreal.EditorAssetLibrary; M=unreal.MaterialEditingLibrary; at=unreal.AssetToolsHelpers.get_asset_tools()
def mat(n):
    p=D+'/'+n
    if eal.does_asset_exist(p): eal.delete_asset(p)
    return at.create_asset(n,D,unreal.Material,unreal.MaterialFactoryNew())
def ex(m,c,x,y): return M.create_material_expression(m,c,x,y)
def cd(m,i,y):
    e=ex(m,unreal.MaterialExpressionPerInstanceCustomData,-900,y); e.set_editor_property('data_index',i); return e
def sp(m,n,v,y):
    e=ex(m,unreal.MaterialExpressionScalarParameter,-900,y); e.set_editor_property('parameter_name',n); e.set_editor_property('default_value',v); return e
def custom(m,code,ins,out,x=-400,y=0):
    e=ex(m,unreal.MaterialExpressionCustom,x,y); e.set_editor_property('code',code); e.set_editor_property('output_type',out)
    L=[]
    for n,_ in ins:
        c=unreal.CustomInput(); c.set_editor_property('input_name',n); L.append(c)
    e.set_editor_property('inputs',L)
    for n,s in ins: assert M.connect_material_expressions(s,'',e,n),n
    return e
F1=unreal.CustomMaterialOutputType.CMOT_FLOAT1; F2=unreal.CustomMaterialOutputType.CMOT_FLOAT2; F3=unreal.CustomMaterialOutputType.CMOT_FLOAT3
P=unreal.MaterialProperty

import os
log=open(S+'../tumor/mk.txt','w')
ui=unreal.FbxImportUI();ui.import_mesh=True;ui.import_as_skeletal=False;ui.mesh_type_to_import=unreal.FBXImportType.FBXIT_STATIC_MESH;ui.import_materials=False;ui.import_textures=False;sd=ui.static_mesh_import_data;sd.combine_meshes=True;sd.auto_generate_collision=False;sd.generate_lightmap_u_vs=False
t=unreal.AssetImportTask(); t.filename=S+'../tumor/SM_Tumor.fbx'; t.destination_path=D; t.automated=True; t.replace_existing=True; t.save=True; t.options=ui; at.import_asset_tasks([t])
sm=eal.load_asset(D+'/SM_Tumor'); b=sm.get_bounding_box(); log.write(f"{b.min} {b.max} uv {unreal.EditorStaticMeshLibrary.get_num_uv_channels(sm,0)}\n")
m=mat('M_Tumor')
def sp2(n,v,y): return sp(m,n,v,y)
uv0=ex(m,unreal.MaterialExpressionTextureCoordinate,-1200,0); uv1=ex(m,unreal.MaterialExpressionTextureCoordinate,-1200,100); uv1.set_editor_property('coordinate_index',1)
beat=sp2('Beat',0,0); hit=sp2('Hit',0,50); swell=sp2('Swell',0,100); rage=sp2('Rage',0,150); dead=sp2('Dead',0,200); tm=ex(m,unreal.MaterialExpressionTime,-1200,300)
hp=ex(m,unreal.MaterialExpressionVectorParameter,-900,250); hp.set_editor_property('parameter_name','HitPos')
L=ex(m,unreal.MaterialExpressionPreSkinnedPosition,-1200,400); N=ex(m,unreal.MaterialExpressionPreSkinnedNormal,-1200,500)
BT='float q=B-(FL(W.x))*4.0; float h=pow(saturate(sin(q)),4)+0.6*pow(saturate(sin(q-1.0)),6);'.replace('FL','')
w=custom(m,'float P=U.x; '+BT+"""
float r=distance(L,HP.xyz); float wob=sin(r*0.11-T*30)*exp(-r*0.014);
float o=P*9*h + P*H*9*wob + P*S*13 + (1-P)*2.2*sin(B*1.3-W.x*14)*saturate(U.x*8+0.35);
return N*o*(1-D);""",[('U',uv0),('W',uv1),('B',beat),('H',hit),('S',swell),('D',dead),('T',tm),('L',L),('N',N),('HP',hp)],F3)
tr=ex(m,unreal.MaterialExpressionTransform,-200,0); tr.set_editor_property('transform_source_type',unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_LOCAL); tr.set_editor_property('transform_type',unreal.MaterialVectorCoordTransform.TRANSFORM_WORLD)
assert M.connect_material_expressions(w,'',tr,''); assert M.connect_material_property(tr,'',P.MP_WORLD_POSITION_OFFSET)
c=custom(m,'float3 f=lerp(float3(.035,.006,.005),float3(.14,.022,.018),saturate(U.x)); f=lerp(f,float3(.55,.48,.38),(1-W.y)); return f*(1-.75*D);',[('U',uv0),('W',uv1),('D',dead)],F3,-400,-300); M.connect_material_property(c,'',P.MP_BASE_COLOR)
fr=ex(m,unreal.MaterialExpressionFresnel,-700,-400); fr.set_editor_property('exponent',3.5)
gi=sp2('Glow',0.5,-50); ri=sp2('Rim',0.12,-100)
e=custom(m,BT+"""
float3 g=lerp(float3(1,.035,.01),float3(1,.22,.03),saturate((1-U.y)*(h+R)));
float3 c=g*(1-U.y)*(1-U.y)*GI*(0.35+1.4*h+1.2*R+2.0*H)+float3(1,.02,.012)*F*RI*(0.5+h)*(1-(1-W.y));
c+=float3(1,.16,.1)*H*0.05*saturate(U.x+.2); return c*(1-D);""",[('U',uv0),('W',uv1),('B',beat),('H',hit),('R',rage),('D',dead),('F',fr),('GI',gi),('RI',ri)],F3,-400,-600); M.connect_material_property(e,'',P.MP_EMISSIVE_COLOR)
r=ex(m,unreal.MaterialExpressionConstant,-300,400); r.r=.28; M.connect_material_property(r,'',P.MP_ROUGHNESS)
M.recompile_material(m); eal.save_loaded_asset(m); sm.set_material(0,m); eal.save_loaded_asset(sm); log.write('done\n'); log.close()

import unreal
S=r"C:/Users/Droga/AppData/Local/Temp/claude/ffd05a74ef3b2bd0/b6d5e220-9a79-46fb-aeee-fecc40ad74be/scratchpad/ruin/"
D='/Game/Arena/FX/Cosmetics'; eal=unreal.EditorAssetLibrary; M=unreal.MaterialEditingLibrary; at=unreal.AssetToolsHelpers.get_asset_tools()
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
def tex(m,t,uv,samp):
    e=ex(m,unreal.MaterialExpressionTextureSample,-600,0); e.texture=t; e.set_editor_property('sampler_type',samp); M.connect_material_expressions(uv,'',e,'UVs'); return e
def v3(n,c,y):
    e=ex(m,unreal.MaterialExpressionVectorParameter,-900,y); e.set_editor_property('parameter_name',n); e.set_editor_property('default_value',unreal.LinearColor(*c,1)); return e

log=open(S+'../cos/mk.txt','w'); ST=unreal.MaterialSamplerType
t=unreal.AssetImportTask(); t.filename=S+'../cos/T_Shapes.png'; t.destination_path=D; t.automated=True; t.replace_existing=True; t.save=True; at.import_asset_tasks([t])
T=eal.load_asset(D+'/T_Shapes'); T.set_editor_property('srgb',False); T.set_editor_property('compression_settings',unreal.TextureCompressionSettings.TC_GRAYSCALE); eal.save_loaded_asset(T)
# sparks
m=mat('M_Sparkle'); m.set_editor_property('blend_mode',unreal.BlendMode.BLEND_ADDITIVE); m.set_editor_property('shading_model',unreal.MaterialShadingModel.MSM_UNLIT); m.set_editor_property('two_sided',True); m.set_editor_property('used_with_instanced_static_meshes',True)
u=custom(m,'return (U*0.97+0.015+float2(fmod(I,4),floor(I/4)))*0.25;',[('U',ex(m,unreal.MaterialExpressionTextureCoordinate,-1000,-200)),('I',cd(m,0,0))],F2,-750,-200); s=tex(m,T,u,ST.SAMPLERTYPE_LINEAR_GRAYSCALE)
c=custom(m,'return float3(R,G,B)*N*(1-A*A)*saturate(A*14)*I;',[('N',s),('A',cd(m,1,100)),('R',cd(m,2,150)),('G',cd(m,3,200)),('B',cd(m,4,250)),('I',sp(m,'Intensity',0.8,300))],F3); M.connect_material_property(c,'',P.MP_EMISSIVE_COLOR); M.recompile_material(m); eal.save_loaded_asset(m)
# cloth, hair, tentacles: vertex colour, alpha = glow
m=mat('M_Cosmetic'); m.set_editor_property('two_sided',True); vc=ex(m,unreal.MaterialExpressionVertexColor,-900,0); fr=ex(m,unreal.MaterialExpressionFresnel,-700,-400); fr.set_editor_property('exponent',3.0)
c=custom(m,'return C*(1-A*.7);',[('C',vc),('A',vc)],F3); 
def vcon(node,n,pin): assert M.connect_material_expressions(vc,pin,node,n)
vcon(c,'A','A'); M.connect_material_property(c,'',P.MP_BASE_COLOR)
tm=ex(m,unreal.MaterialExpressionTime,-1200,300); c=custom(m,'return C*A*(1.5+0.5*sin(T*4))+C*F*0.35;',[('C',vc),('A',vc),('F',fr),('T',tm)],F3,-400,200); vcon(c,'A','A'); M.connect_material_property(c,'',P.MP_EMISSIVE_COLOR)
r=ex(m,unreal.MaterialExpressionConstant,-300,400); r.r=.62; M.connect_material_property(r,'',P.MP_ROUGHNESS); M.recompile_material(m); eal.save_loaded_asset(m)
# skins
m=mat('M_Skin'); m.set_editor_property('blend_mode',unreal.BlendMode.BLEND_TRANSLUCENT); m.set_editor_property('shading_model',unreal.MaterialShadingModel.MSM_UNLIT); m.set_editor_property('used_with_skeletal_mesh',True)
L=ex(m,unreal.MaterialExpressionPreSkinnedPosition,-1200,400); Vi=ex(m,unreal.MaterialExpressionVertexInterpolator,-1000,400); M.connect_material_expressions(L,'',Vi,''); fr=ex(m,unreal.MaterialExpressionFresnel,-700,-400); fr.set_editor_property('exponent',2.5); nw=ex(m,unreal.MaterialExpressionPixelNormalWS,-900,-500); tm=ex(m,unreal.MaterialExpressionTime,-1200,300)
col,col2=v3('Color',(1,.1,.02),0),v3('Color2',(0,0,0),50); kd=sp(m,'Kind',0,100); pw=sp(m,'Power',1,150)
COM="""float3 p=L*0.11; float nz=0.5+0.25*(sin(p.x*2.1+sin(p.y*1.7)*1.6)+sin(p.y*2.3+sin(p.z*1.9)*1.7)*sin(p.z*2.0+p.x)); float li=0.25+0.75*saturate(dot(N,normalize(float3(-.5,.2,.8))));
float crack=pow(saturate(1-abs(sin(nz*14+L.z*.05))*2.2),1.5); float3 e=0; float o=0;
if(K<0.5){ e=C*F*PW*(0.8+0.2*sin(T*5)); o=F*0.5; }
else if(K<1.5){ e=lerp(D*li*.05,C*(0.7+0.3*sin(T*3+L.z*.1)),crack)*PW; o=0.82; }
else if(K<2.5){ e=(C*li*.10+C*F*.8)*PW; o=0.35+0.5*F+0.2*nz; }
else if(K<3.5){ float sp=pow(saturate(dot(N,normalize(float3(-.6,.1,.8)))),9); e=(C*(li*.16+.03)+D*sp*.6+C*F*.25)*PW; o=0.86; }
else if(K<4.5){ e=C*pow(F,1.5)*PW; o=0.93; }
else if(K<5.5){ float b=smoothstep(.45,.55,nz+sin(L.z*.06)*.12); e=C*li*.10*PW; o=b*.85; }
else { float st=step(.985,frac(sin(dot(floor(L*.9),float3(12.9,78.2,37.7)))*43758.5)); e=(C*pow(F,1.3)+D*st*(0.5+0.5*sin(T*3+L.x))*2)*PW; o=0.95; }
"""
IN=[('L',Vi),('N',nw),('F',fr),('T',tm),('C',col),('D',col2),('K',kd),('PW',pw)]
c=custom(m,COM+'return e;',IN,F3); M.connect_material_property(c,'',P.MP_EMISSIVE_COLOR); c=custom(m,COM+'return saturate(o);',IN,F1,-400,300); M.connect_material_property(c,'',P.MP_OPACITY); M.recompile_material(m); eal.save_loaded_asset(m)
mon=eal.load_asset('/Game/Arena/FX/Monsters/M_Monster')
for n in ('Fedora','TopHat','WitchHat','PartyHat','KingCrown','WardenCrown','BullHorns','Halo','ShardCrown','IceCrown','FlameCrown','SpikedHelm','MinerHelm','Candles','FacelessHood','CatEars','ChefHat','Pumpkin','SkullMask','PlagueMask','OniMask','ThirdEye','Visor','GasMask','Coffin','SpinePlates','Greatsword','ShardCluster'):
    k=imp('../cos/SM_'+n,False) if False else None
    ui=unreal.FbxImportUI();ui.import_mesh=True;ui.import_as_skeletal=False;ui.mesh_type_to_import=unreal.FBXImportType.FBXIT_STATIC_MESH;ui.import_materials=False;ui.import_textures=False;ui.static_mesh_import_data.auto_generate_collision=False;ui.static_mesh_import_data.combine_meshes=True
    t=unreal.AssetImportTask(); t.filename=S+'../cos/SM_'+n+'.fbx'; t.destination_path=D; t.automated=True; t.replace_existing=True; t.save=True; t.options=ui; at.import_asset_tasks([t]); k=eal.load_asset(D+'/SM_'+n); k.set_material(0,mon); eal.save_loaded_asset(k); log.write(n+' ')
log.write('done'); log.close()

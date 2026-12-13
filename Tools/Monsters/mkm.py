import unreal
S=r"C:/Users/Droga/AppData/Local/Temp/claude/ffd05a74ef3b2bd0/b6d5e220-9a79-46fb-aeee-fecc40ad74be/scratchpad/ruin/"
D='/Game/Arena/FX/Monsters'; eal=unreal.EditorAssetLibrary; M=unreal.MaterialEditingLibrary; at=unreal.AssetToolsHelpers.get_asset_tools()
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

log=open(S+'../mon/mk.txt','w')
def imp(f,skel):
    ui=unreal.FbxImportUI();ui.import_mesh=True;ui.import_as_skeletal=skel;ui.mesh_type_to_import=unreal.FBXImportType.FBXIT_SKELETAL_MESH if skel else unreal.FBXImportType.FBXIT_STATIC_MESH;ui.import_animations=False;ui.import_materials=False;ui.import_textures=False;ui.create_physics_asset=False
    if skel: ui.skeletal_mesh_import_data.set_editor_property('normal_import_method',unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    else: ui.static_mesh_import_data.auto_generate_collision=False
    t=unreal.AssetImportTask(); t.filename=S+'../mon/'+f+'.fbx'; t.destination_path=D; t.automated=True; t.replace_existing=True; t.save=True; t.options=ui; at.import_asset_tasks([t]); return eal.load_asset(D+'/'+f)
m=mat('M_Monster'); m.set_editor_property('used_with_skeletal_mesh',True)
def v3(n,c,y):
    e=ex(m,unreal.MaterialExpressionVectorParameter,-900,y); e.set_editor_property('parameter_name',n); e.set_editor_property('default_value',unreal.LinearColor(*c,1)); return e
uv0=ex(m,unreal.MaterialExpressionTextureCoordinate,-1200,0); uv1=ex(m,unreal.MaterialExpressionTextureCoordinate,-1200,100); uv1.set_editor_property('coordinate_index',1); tm=ex(m,unreal.MaterialExpressionTime,-1200,300); L=ex(m,unreal.MaterialExpressionPreSkinnedPosition,-1200,400)
Vi=ex(m,unreal.MaterialExpressionVertexInterpolator,-1000,400); M.connect_material_expressions(L,'',Vi,'')
fr=ex(m,unreal.MaterialExpressionFresnel,-700,-400); fr.set_editor_property('exponent',3.0)
flesh,bonec,glow=v3('Flesh',(.16,.018,.014),0),v3('Bone',(.42,.36,.28),50),v3('Glow',(1,.04,.02),100)
q={n:sp(m,n,d,400+50*i) for i,(n,d) in enumerate((('GlowPower',.5),('Hit',0),('Charge',0),('Frost',0),('Burn',0),('Dead',0),('Shock',0),('Rim',.12)))}
NZ="float3 p=L*0.075; float nz=0.5+0.25*(sin(p.x*2.1+sin(p.y*1.7)*1.6)+sin(p.y*2.3+sin(p.z*1.9)*1.7)*sin(p.z*2.0+p.x)); float ice=smoothstep(0.0,0.35,FR*1.45-(1-W.y)*0.75-nz*0.3); "
c=custom(m,NZ+"float3 c=lerp(FL*(0.55+0.9*nz),BO*(0.75+0.4*nz),saturate(U.x)); c*=0.25+0.75*smoothstep(0.2,0.7,W.x); c=lerp(c,float3(.5,.68,.78),ice*.85); c*=1-.85*BU; c*=1-.8*DE; return c;",
 [('U',uv0),('W',uv1),('L',Vi),('FL',flesh),('BO',bonec),('FR',q['Frost']),('BU',q['Burn']),('DE',q['Dead'])],F3); M.connect_material_property(c,'',P.MP_BASE_COLOR)
e=custom(m,NZ+"""float g=1-U.y; g*=g; float pl=0.65+0.35*sin(T*5+L.x*0.05);
float3 c=GL*g*(GP*pl*(1-ice)+CH*2.5+HI*1.2);
c+=GL*F*(RI*(1-ice)+CH*0.35); c+=GL*CH*CH*0.03;
c+=float3(1,.30,.22)*HI*(0.06+0.5*F);
c+=float3(.05,.42,.62)*ice*(0.10+1.1*F);
float em=saturate((sin(nz*13+T*3)*0.5+0.5)*1.6-0.75)*(0.6+0.4*sin(T*11+L.z*.2)); c+=float3(1,.16,.01)*BU*(em*0.28+F*0.4);
c+=float3(.25,.65,1)*SH*(F*0.8+0.02)*(0.75+0.25*sin(T*30));
return c*(1-DE);""",[('U',uv0),('W',uv1),('L',Vi),('T',tm),('F',fr),('GL',glow),('GP',q['GlowPower']),('HI',q['Hit']),('CH',q['Charge']),('FR',q['Frost']),('BU',q['Burn']),('DE',q['Dead']),('SH',q['Shock']),('RI',q['Rim'])],F3,-400,-600); M.connect_material_property(e,'',P.MP_EMISSIVE_COLOR)
r=custom(m,'return lerp(lerp(0.34,0.5,saturate(U.x)),0.12,saturate(FR))+0.3*BU;',[('U',uv0),('FR',q['Frost']),('BU',q['Burn'])],F1,-400,300); M.connect_material_property(r,'',P.MP_ROUGHNESS); M.recompile_material(m); eal.save_loaded_asset(m); mon=m
# ice
m=mat('M_Ice'); m.set_editor_property('blend_mode',unreal.BlendMode.BLEND_TRANSLUCENT); m.set_editor_property('shading_model',unreal.MaterialShadingModel.MSM_UNLIT); m.set_editor_property('two_sided',True)
fr=ex(m,unreal.MaterialExpressionFresnel,-700,-400); fr.set_editor_property('exponent',2.0); cr=sp(m,'Crack',0,0)
c=custom(m,'return float3(.01,.11,.17)*(0.12+1.3*F)+float3(.1,.2,.25)*CR*.5;',[('F',fr),('CR',cr)],F3); M.connect_material_property(c,'',P.MP_EMISSIVE_COLOR); c=custom(m,'return saturate(0.14+0.45*F+CR*.25);',[('F',fr),('CR',cr)],F1,-400,200); M.connect_material_property(c,'',P.MP_OPACITY); M.recompile_material(m); eal.save_loaded_asset(m); ice=m
# signs on the ground: 0 ring, 1 target mark, 2 charge lane, 3 slow ring
m=mat('M_Sign'); m.set_editor_property('blend_mode',unreal.BlendMode.BLEND_ADDITIVE); m.set_editor_property('shading_model',unreal.MaterialShadingModel.MSM_UNLIT); m.set_editor_property('two_sided',True)
uv=ex(m,unreal.MaterialExpressionTextureCoordinate,-1200,0); tm=ex(m,unreal.MaterialExpressionTime,-1200,300); col=v3('Color',(1,.05,.02),0); kd=sp(m,'Kind',0,100); fl=sp(m,'Fill',1,150); pw=sp(m,'Power',1,200)
c=custom(m,"""float2 q=U*2-1; float r=length(q); float a=atan2(q.y,q.x); float s=0;
if(K<0.5){ s=smoothstep(.04,0,abs(r-.9)); s*=0.75+0.25*sin(a*6+T*3); }
else if(K<1.5){ float b=a+T*1.6; s=smoothstep(.07,0,abs(r-.8))*step(.25,abs(sin(b*2)))+step(abs(sin(b*2)),.07)*step(.62,r)*step(r,.98)+smoothstep(.12,.06,r); }
else if(K<2.5){ float x=U.x; float y=abs(q.y); float edge=smoothstep(.80,.9,y)*step(y,.98); float chev=step(.55,frac(x*7-T*2.5-y*.8)); s=(edge*.9+chev*.35*step(y,.8))*(0.25+0.75*step(x,FI)); s+=smoothstep(.03,0,abs(x-FI))*step(y,.9); }
else { s=smoothstep(.06,0,abs(r-.9))*step(0.2,abs(sin(a*3-T)))+smoothstep(.04,0,abs(abs(q.x*cos(floor((a+0.5236)/1.0472)*1.0472)+q.y*sin(floor((a+0.5236)/1.0472)*1.0472))-.5))*0.0+smoothstep(.035,0,abs(sin(a*3))*r)*step(r,.75)*.6; }
return C*s*PW;""",[('U',uv),('T',tm),('C',col),('K',kd),('FI',fl),('PW',pw)],F3); M.connect_material_property(c,'',P.MP_EMISSIVE_COLOR); M.recompile_material(m); eal.save_loaded_asset(m)
for n in ('Ripper','Skitter','Watcher','Juggernaut','Stalker','Warden'):
    k=imp('SK_'+n,True); ms=k.get_editor_property('materials')
    for i in range(len(ms)): x=ms[i]; x.set_editor_property('material_interface',mon); ms[i]=x
    k.set_editor_property('materials',ms); eal.save_loaded_asset(k); b=k.get_bounds(); log.write(f"{n} {b.origin.to_tuple()} {b.box_extent.to_tuple()}\n")
i=imp('SM_Ice',False); i.set_material(0,ice); eal.save_loaded_asset(i); b=i.get_bounding_box(); log.write(f"ice {b.max.to_tuple()}\n"); log.write('done\n'); log.close()

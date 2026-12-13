import bpy,math,random; from mathutils import Vector,Matrix
D=r"C:/Users/Droga/AppData/Local/Temp/claude/ffd05a74ef3b2bd0/b6d5e220-9a79-46fb-aeee-fecc40ad74be/scratchpad/mon/"; random.seed(4); bpy.ops.wm.read_factory_settings(use_empty=True); V=[];F=[]
for k in range(11):
    a=k*6.283/10; r=.0 if k==10 else random.uniform(.22,.38); h=1.75 if k==10 else random.uniform(.8,1.5); w=.36 if k==10 else random.uniform(.12,.2); tilt=0 if k==10 else random.uniform(.12,.4)
    M=Matrix.Translation((r*math.cos(a),r*math.sin(a),-.05))@Matrix.Rotation(tilt,4,Vector((-math.sin(a),math.cos(a),0)))@Matrix.Rotation(random.uniform(0,1),4,'Z'); b=len(V)
    for z,s in ((0,.75),(h*.6,1),(h*.82,.8)):
        for q in range(6): V.append(M@Vector((w*s*math.cos(q*1.0472),w*s*math.sin(q*1.0472),z)))
    V.append(M@Vector((w*.2,0,h)))
    for j in (0,6):
        for q in range(6): F.append((b+j+q,b+j+(q+1)%6,b+j+6+(q+1)%6,b+j+6+q))
    for q in range(6): F.append((b+12+q,b+12+(q+1)%6,b+18))
m=bpy.data.meshes.new('SM_Ice'); m.from_pydata(V,[],F); m.update(); m.uv_layers.new(name='UV0'); m.materials.append(bpy.data.materials.new('I')); o=bpy.data.objects.new('SM_Ice',m); bpy.context.collection.objects.link(o); o.select_set(True)
bpy.ops.export_scene.fbx(filepath=D+'SM_Ice.fbx',use_selection=True,mesh_smooth_type='FACE',axis_forward='-Y',axis_up='Z',apply_unit_scale=True)

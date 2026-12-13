import bpy,numpy as np,sys,glob,os,math
from mathutils import Vector
S=r"C:/Users/Droga/AppData/Local/Temp/claude/ffd05a74ef3b2bd0/b6d5e220-9a79-46fb-aeee-fecc40ad74be/scratchpad/"
names=sys.argv[sys.argv.index('--')+1:]
BACK=('Coffin','SpinePlates','Greatsword','ShardCluster')
COL=dict(Fedora=((.03,.03,.035),(.3,.02,.02)),TopHat=((.02,.02,.025),(.5,.05,.05)),WitchHat=((.05,.02,.09),(.4,.25,.1)),PartyHat=((.6,.05,.3),(.9,.8,.2)),KingCrown=((.2,.1,.02),(.8,.5,.1)),FacelessHood=((.015,.015,.02),(.1,.1,.1)),Pumpkin=((.6,.18,.02),(.1,.2,.03)),OniMask=((.45,.02,.02),(.8,.75,.6)),SpikedHelm=((.1,.1,.11),(.5,.45,.4)),MinerHelm=((.6,.4,.03),(.2,.2,.2)))
def clear(): bpy.ops.wm.read_factory_settings(use_empty=True)
def mesh(n):
    d=np.load(S+'mon/'+n+'.npz'); m=bpy.data.meshes.new('SM_'+n); m.from_pydata((d['V']*.01).tolist(),[],d['F'].tolist()); m.update()
    li=np.empty(len(m.loops),int); m.loops.foreach_get('vertex_index',li)
    for un,k in (('UV0','U0'),('UV1','U1')): l=m.uv_layers.new(name=un); l.data.foreach_set('uv',d[k][li].astype('f4').ravel())
    m.polygons.foreach_set('use_smooth',[True]*len(m.polygons)); m.materials.append(bpy.data.materials.new('M')); o=bpy.data.objects.new('SM_'+n,m); bpy.context.collection.objects.link(o); bpy.context.view_layer.objects.active=o; o.select_set(True)
    # polish: relax the voxel steps, keep the volume, then thin out the triangles
    sm=o.modifiers.new('s','LAPLACIANSMOOTH'); sm.iterations=6; sm.lambda_factor=.25; sm.use_volume_preserve=True
    dc=o.modifiers.new('d','DECIMATE'); dc.ratio=min(1,float(d['tris'])/len(d['F'])); wn=o.modifiers.new('w','WEIGHTED_NORMAL'); return o
for n in names:
    clear(); o=mesh(n); bpy.ops.export_scene.fbx(filepath=S+f'cos/SM_{n}.fbx',use_selection=True,use_mesh_modifiers=True,mesh_smooth_type='OFF',axis_forward='-Y',axis_up='Z',apply_unit_scale=True)
# preview on the hero
clear(); bpy.ops.import_scene.fbx(filepath=r'C:/DROGUNZ_STORY/Unreal_Export/Character/SK_Drogunz.fbx')
hero=[o for o in bpy.data.objects if o.type=='MESH']; t=bpy.data.images.load(r'C:/DROGUNZ_STORY/Unreal_Export/Textures/T_Drogunz_BC.png')
for m in hero:
    mt=bpy.data.materials.new('x'); mt.use_nodes=True; nn=mt.node_tree.nodes.new('ShaderNodeTexImage'); nn.image=t; mt.node_tree.links.new(nn.outputs[0],mt.node_tree.nodes['Principled BSDF'].inputs[0]); m.data.materials.clear(); m.data.materials.append(mt)
s=bpy.context.scene; w=bpy.data.worlds.new('w'); s.world=w; w.use_nodes=True; w.node_tree.nodes['Background'].inputs[0].default_value=(.05,.05,.06,1)
for p,e in (((1.2,-1.6,2.6),60),((-1.4,-.8,2.2),40),((0,1.6,2.6),50)):
    l=bpy.data.objects.new('l',bpy.data.lights.new('l','POINT')); l.data.energy=e; l.location=p; s.collection.objects.link(l)
c=bpy.data.objects.new('c',bpy.data.cameras.new('c')); s.collection.objects.link(c); s.camera=c; s.render.engine='CYCLES'; s.cycles.samples=20; s.render.resolution_x=300; s.render.resolution_y=300
for n in names:
    bpy.ops.object.select_all(action='DESELECT'); o=mesh(n); o.rotation_euler=(0,0,-math.pi/2); o.location=(0,.036,1.335) if n in BACK else (0,.016,1.605)
    mt=o.data.materials[0]; mt.use_nodes=True; nt=mt.node_tree; b=nt.nodes['Principled BSDF']; uv=nt.nodes.new('ShaderNodeUVMap'); uv.uv_map='UV0'; sp=nt.nodes.new('ShaderNodeSeparateXYZ'); nt.links.new(uv.outputs[0],sp.inputs[0]); mx=nt.nodes.new('ShaderNodeMix'); mx.data_type='RGBA'; nt.links.new(sp.outputs[0],mx.inputs[0])
    f,bo=COL.get(n,((.08,.06,.06),(.5,.45,.36))); mx.inputs[6].default_value=f+(1,); mx.inputs[7].default_value=bo+(1,); nt.links.new(mx.outputs[2],b.inputs['Base Color']); b.inputs['Emission Color'].default_value=(1,.45,.1,1); nt.links.new(sp.outputs[1],b.inputs['Emission Strength']); b.inputs['Roughness'].default_value=.45
    loc=(1.1,1.6,2.0) if n in BACK else (.55,-.85,1.98); at=(0,.1,1.25) if n in BACK else (0,0,1.78); c.location=loc; c.rotation_euler=(Vector(at)-Vector(loc)).to_track_quat('-Z','Y').to_euler(); s.render.filepath=S+f'cos/p_{n}.png'; bpy.ops.render.render(write_still=True); bpy.data.objects.remove(o)

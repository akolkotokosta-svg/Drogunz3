import bpy,numpy as np,math
from mathutils import Vector
D=r"C:/Users/Droga/AppData/Local/Temp/claude/ffd05a74ef3b2bd0/b6d5e220-9a79-46fb-aeee-fecc40ad74be/scratchpad/tumor/"
d=np.load(D+'t.npz'); bpy.ops.wm.read_factory_settings(use_empty=True)
m=bpy.data.meshes.new('SM_Tumor'); m.from_pydata((d['V']*.01).tolist(),[],d['F'].tolist()); m.update()
li=np.empty(len(m.loops),int); m.loops.foreach_get('vertex_index',li)
for n,k in (('UV0','U0'),('UV1','U1')):
    l=m.uv_layers.new(name=n); l.data.foreach_set('uv',d[k][li].astype('f4').ravel())
m.polygons.foreach_set('use_smooth',[True]*len(m.polygons))
o=bpy.data.objects.new('SM_Tumor',m); bpy.context.collection.objects.link(o); o.select_set(True); bpy.context.view_layer.objects.active=o
mat=bpy.data.materials.new('Flesh'); m.materials.append(mat)
mod=o.modifiers.new('d','DECIMATE'); mod.ratio=min(1,55000/len(d['F']))
bpy.ops.export_scene.fbx(filepath=D+'SM_Tumor.fbx',use_selection=True,use_mesh_modifiers=True,mesh_smooth_type='OFF',axis_forward='-Y',axis_up='Z',apply_unit_scale=True)
# preview
mat.use_nodes=True; nt=mat.node_tree; b=nt.nodes['Principled BSDF']; uv=nt.nodes.new('ShaderNodeUVMap'); uv.uv_map='UV0'; sp=nt.nodes.new('ShaderNodeSeparateXYZ'); nt.links.new(uv.outputs[0],sp.inputs[0])
b.inputs['Base Color'].default_value=(.25,.03,.025,1); b.inputs['Roughness'].default_value=.3; b.inputs['Emission Color'].default_value=(1,.08,.02,1); nt.links.new(sp.outputs[1],b.inputs['Emission Strength'])
s=bpy.context.scene; w=bpy.data.worlds.new('w'); s.world=w; 
c=bpy.data.objects.new('c',bpy.data.cameras.new('c')); s.collection.objects.link(c); c.location=(-3.2,0,5.2); c.rotation_euler=(Vector((0,0,.4))-c.location).to_track_quat('-Z','Y').to_euler(); s.camera=c
for p,e in (((-3,3,4),300),((3,-2,3),200)):
    l=bpy.data.objects.new('l',bpy.data.lights.new('l','POINT')); l.data.energy=e; l.location=p; s.collection.objects.link(l)
s.render.engine='CYCLES'; s.cycles.samples=32; s.render.resolution_x=800; s.render.resolution_y=600; s.render.filepath=D+'prev.png'; bpy.ops.render.render(write_still=True)
